/* SPDX-License-Identifier: GPL-3.0-only */
#include <Arduino.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>
#include <cstring>
#include <initializer_list>
#include "../BoardConfig.h"
#include "../ProductIdentity.h"
#include "BufferedDisplay.h"
#include "lcd_reset.h"
#include "gt911_point.h"
#include "rtal_host.h"
#include "orrery_bridge.h"
#include "rtal_touch.h"
#include "rtal_knob_ui.h"
#include "rtal_celestial.h"
#include "rtal_touch_queue.h"
#include "rtal_edit_step.h"
#include "rtal_library.h"
#include "rtal_mix_ui.h"
#include "orrery/dock/hb_module.h"
static Arduino_ESP32QSPI bus(RTAL_LCD_CS,RTAL_LCD_CLK,RTAL_LCD_D0,RTAL_LCD_D1,RTAL_LCD_D2,RTAL_LCD_D3);
static Arduino_NV3041A lcd(&bus,GFX_NOT_DEFINED,0,true);
static fmui::BufferedDisplay display;
static rtal_panel_frame_t *frame,*incoming;
static std::atomic<uint32_t> unchanged{0};
static bool lcdOK,touchOK,portrait,compareEnabled;
static uint8_t addr=0x5D;
static std::atomic<uint32_t> events{0},retries{0},readErrors{0},touchTimeout{0},flushMax{0},renderMax{0},updates{0};
static constexpr uint16_t BG=JOVI_BG,PANEL=JOVI_PANEL,EDGE=JOVI_EDGE,WHITE=JOVI_WHITE,ACC=JOVI_GOLD,TEAL=JOVI_TEAL,GREEN=JOVI_GREEN,RED=JOVI_RED,MUTED=JOVI_MUTED;
static std::atomic<unsigned> editStep{RTAL_KNOB_BUTTON_STEPS}, savedStep{0};
static std::atomic<bool> stepStorageReady{false}, stepSaveError{false}, stepSaveIdle{false};
static const char* stepStatus(){
    if(!stepStorageReady.load())return "RAM ONLY";
    if(editStep.load()==savedStep.load())return "SAVED";
    if(stepSaveError.load())return "SAVE ERROR";
    if(savedStep.load()==0&&editStep.load()==RTAL_KNOB_BUTTON_STEPS)return "DEFAULT";
    return "PENDING";
}
static const char* tabs[]={"PLAY","STRINGS","LEAD","BASS","DRUMS","MIX","CHORDS","STEPS","SONG","PARTS","FX SEQ","ECHO"};
static const uint8_t pages[]={11,0,1,2,3,5,4,9,10,7,8,6};
static const char* sections[]={"INTRO","MAIN","LIFT","OUTRO"};
static bool gtRead(uint16_t reg,uint8_t*out,unsigned n){Wire.beginTransmission(addr);Wire.write((uint8_t)(reg>>8));Wire.write((uint8_t)reg);if(Wire.endTransmission(false)!=0)return false;if(Wire.requestFrom(addr,(uint8_t)n)!=(size_t)n)return false;for(unsigned i=0;i<n;i++)out[i]=Wire.read();return true;}
static bool gtClear(){Wire.beginTransmission(addr);Wire.write(0x81);Wire.write(0x4e);Wire.write(0);return Wire.endTransmission()==0;}
static void gtReset(uint8_t wanted){pinMode(RTAL_TOUCH_RST,OUTPUT);pinMode(RTAL_TOUCH_INT,OUTPUT);digitalWrite(RTAL_TOUCH_RST,LOW);digitalWrite(RTAL_TOUCH_INT,wanted==0x14?HIGH:LOW);delay(20);digitalWrite(RTAL_TOUCH_RST,HIGH);delay(10);digitalWrite(RTAL_TOUCH_INT,LOW);delay(50);pinMode(RTAL_TOUCH_INT,INPUT);delay(20);}
static bool gtBegin(){gtReset(0x5D);if(!Wire.begin(RTAL_TOUCH_SDA,RTAL_TOUCH_SCL,100000))return false;Wire.setTimeOut(10);uint8_t p[4];if(!gtRead(0x8140,p,4)){addr=0x14;if(!gtRead(0x8140,p,4)){gtReset(0x14);if(!gtRead(0x8140,p,4))return false;}}if(gtRead(0x8048,p,4))portrait=(p[0]|p[1]<<8)==272&&(p[2]|p[3]<<8)==480;gtClear();return true;}
// -2 bus/invalid data, -1 no new report, 0 release, 1 touch.
static int gtPoll(int&x,int&y){uint8_t st;if(!gtRead(0x814e,&st,1))return -2;if(!(st&0x80))return -1;unsigned n=st&15;uint8_t p[8];bool good=!n||(n<=5&&gtRead(0x814f,p,8));if(!gtClear()||!good)return -2;if(!n)return 0;gt911DecodePoint(p,x,y);return gt911MapPoint(x,y,RTAL_TOUCH_SWAP_XY||portrait,RTAL_TOUCH_FLIP_X,RTAL_TOUCH_FLIP_Y)?1:-2;}
static unsigned view=0; // 0 editor, 1 keys, 2 library, 3 system, 4 MIDI
static bool libUser=false;
static unsigned factoryPage=0;
static unsigned libPage=0,libSlot=0,libAction=0; // 0 normal,1 overwrite,2 delete,3 copy target,4 rename,5 save as
static unsigned libSource=0;
static char libEdit[24]={0};
static const char *libStatus(){if(jovi_lib_busy())return "WRITING";if(!jovi_lib_online())return "NO SD";if(frame&&frame->running)return "STOP TO SAVE";switch(jovi_lib_status()){case 2:return "SAVED";case 3:return "SAVE ERROR";case 4:return "REFUSED";case 5:return "LOADED";default:return "READY";}}
static const char libKeys[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_.";
enum Paint : unsigned { PAINT_HEADER=1,PAINT_TABS=2,PAINT_BODY=4,PAINT_FOOTER=8,PAINT_K0=16,PAINT_K_ALL=240,PAINT_ALL=255,PAINT_METERS=256 };
static unsigned dirty=PAINT_ALL;
static bool shift=false,held=false,pending=false,releaseNeeded=false;
static int key=-1,drag=-1,repeat=0,knobRepeat=-1,knobDir=0,awaitPage=-1;
static int mixDrag=-1,mixLast=-1,mixRepeatPart=-1,mixRepeatDir=0;
static std::atomic<uint32_t> mixFaders{0},mixSteps{0},mixRepeats{0},mixSwitches{0};
static uint8_t gesturePage,gestureSetup;static bool gestureShift;
static uint32_t nextRepeat,lastGood,pageRequest;
static rtal_knob_drag_t dragState;
static std::atomic<uint32_t> knobTaps{0},knobRepeats{0},knobDrags{0},knobTicks{0},pollMax{0},fullPaints{0},partialPaints{0};
static rtal_panel_event_t pendingEvent;
static RtalTouchQueue touchQueue;
static std::atomic<uint32_t> dispatchMax{0},paintSliceMax{0},inputResync{0},pollSeparate{0},paintSlices{0},pollStackFree{0};
static uint32_t lastPoll=0,seenDrops=0;
static bool resyncContact=false;
static uint32_t resyncSince=0;
static bool push(uint8_t k,uint8_t id,int16_t v=0){if(pending)return false;rtal_panel_event_t e{k,id,v};if(rtal_host_panel_send(e))events++;else{pending=true;pendingEvent=e;retries++;}return true;}
static void retryEvent(){if(pending&&rtal_host_panel_send(pendingEvent)){pending=false;events++;}if(!pending&&releaseNeeded){releaseNeeded=false;push(RTAL_RELEASE,0);}}
static void releaseKey(){if(key>=0){if(pending)releaseNeeded=true;else push(RTAL_KEY,(uint8_t)key,0);key=-1;dirty|=PAINT_BODY;}}
static void clearKnobGesture(){if(drag>=0)dirty|=PAINT_K0<<drag;if(knobRepeat>=0)dirty|=PAINT_K0<<knobRepeat;drag=-1;knobRepeat=-1;knobDir=0;}
static unsigned mixDirtyPart(unsigned part){for(unsigned c=0;c<6;c++)if(rtal_mix_parts[c]==part)return c<4?(PAINT_K0<<c):PAINT_BODY;return 0;}
static void endMixGesture(){if(mixRepeatPart>=0)dirty|=mixDirtyPart(mixRepeatPart);mixDrag=mixLast=mixRepeatPart=-1;mixRepeatDir=0;}
static void endTouch(){releaseKey();held=false;clearKnobGesture();repeat=0;endMixGesture();}
static void text(int x,int y,const char*s,uint16_t c=WHITE,unsigned sz=1){display.studioText(x,y,s,c,sz);}
// Proportional, native-resolution glyphs; trim only at a character boundary.
static void fitText(int x,int y,int w,const char*s,uint16_t c=WHITE,unsigned sz=1,int align=0){
    char b[80];unsigned n=0;int len=0;
    while(s[n]&&n<79){int a=jovi_glyph(sz,(unsigned char)s[n]).advance;if(len+a>w)break;len+=a;b[n]=s[n];n++;}
    b[n]=0;if(align==1)x+=(w-len)/2;else if(align==2)x+=w-len;
    text(x,y,b,c,sz);
}
static void tile(int x,int y,int w,int h,const char*s,bool active=false,uint16_t color=PANEL){
    display.fillRect(x,y,w,h,active?JOVI_GOLD_DARK:color);
    if(active)display.fillRect(x,y+h-2,w,2,ACC);
    else display.fillRect(x,y+h-1,w,1,EDGE);
    fitText(x+2,y+(h-10)/2,w-4,s,active?JOVI_GOLD_LIGHT:WHITE,1,1);
}
static uint16_t originalColor(uint16_t c){
    if(c==0)return BG;
    if(c==0xffff)return WHITE;
    if(c==HB_RGB(255,150,60))return ACC;
    if(c==HB_RGB(235,205,130))return JOVI_GOLD_LIGHT;
    if(c==HB_RGB(90,120,170))return TEAL;
    if(c==HB_RGB(110,110,110))return MUTED;
    if(c==HB_RGB(50,46,40))return JOVI_DISABLED;
    return c; // FX event colours retain their distinct meanings
}
static int sy(int y,bool lower,bool cards){
    if(!cards)return 79+((y-48)*139)/192;
    if(lower){if(frame->page==5){switch(y){case 136:return 153;case 158:return 165;case 180:return 177;case 191:return 189;case 200:return 201;case 220:return 211;}}return rtal_celestial_lower_y(frame->page,y);}
    return 79+((y-48)*57)/80;
}
static void drawOriginalRegion(bool lower,bool cards){
    int top=lower?(cards?rtal_celestial_knob_bottom(frame->page):136):79;
    int bottom=lower?220:(cards?rtal_celestial_knob_bottom(frame->page):136);
    for(unsigned i=0;i<frame->count&&i<RTAL_PANEL_OPS;i++){
        const auto&o=frame->op[i];if((o.y>=128)!=lower)continue;
        int x=o.x*2,y=sy(o.y,lower,cards),w=o.w*2;uint16_t c=originalColor(o.color);
        if(o.text){int sz=o.big?2:1;if(jovi_text_width(o.s,sz)>w||y+(int)jovi_font_height(sz)>bottom)sz=1;
            if(y>=top&&y+(int)jovi_font_height(sz)<=bottom&&x>=0&&x<480)fitText(x,y,std::min(w,480-x),o.s,c,sz,o.center);}
        else if(o.w>0&&o.h>0){int end=sy(o.y+o.h,lower,cards);int h=std::max(1,end-y);if(y<top){h-=top-y;y=top;}if(y+h>bottom)h=bottom-y;if(h>0)display.fillRect(x,y,w,h,c);}
    }
}
static void drawKnob(unsigned k,const rtal_knob_ui_t&d){
    int x=k*120+3,bottom=rtal_celestial_knob_bottom(frame->page),by=rtal_celestial_button_y(frame->page);
    display.fillRect(x,79,114,bottom-79,BG);
    // Blank SONG fields are status, not pretend controls.
    if(!d.valid||!d.label[0]){
        if(frame->page==10&&!shift){fitText(x+4,87,106,k==1?"ARRANGEMENT":"16 SLOTS",MUTED,1,1);fitText(x+4,104,106,k==1?"A - D":"ORDER",TEAL,2,1);}
        return;
    }
    display.fillRect(x,79,114,bottom-79,PANEL);display.fillRect(x,79,114,1,EDGE);
    const char*label=d.label;
    if(frame->page==11&&!shift){static const char*names[]={"INTENSITY","MOVEMENT","BRIGHTNESS","SPACE"};label=names[k];}
    fitText(x+3,81,108,label,MUTED,1,1);
    int vy=bottom==136?91:bottom==151?92:98;
    unsigned sz=bottom==136?2:3;
    while(sz>1&&(jovi_text_width(d.value,sz)>106||vy+(int)jovi_font_height(sz)>by-5))sz--;
    bool lit=d.enabled&&(shift||d.color!=HB_RGB(110,110,110));
    fitText(x+4,vy,106,d.value,lit?WHITE:MUTED,sz,1);
    int barY=by-5;
    display.fillRect(x+5,barY,104,2,EDGE);
    int fill=104*d.bar/100;if(fill)display.fillRect(x+5,barY,fill,2,lit?TEAL:JOVI_DISABLED);
    if(!d.enabled){fitText(x+4,by+(bottom-by-10)/2,106,"NOT AVAILABLE",MUTED,1,1);return;}
    bool minus=knobRepeat==(int)k&&knobDir<0,plus=knobRepeat==(int)k&&knobDir>0;
    display.fillRect(x,by,54,bottom-by,minus?TEAL:JOVI_HEADER);
    display.fillRect(x+60,by,54,bottom-by,plus?TEAL:JOVI_HEADER);
    display.fillRect(x,by,54,1,EDGE);display.fillRect(x+60,by,54,1,EDGE);
    if(drag==(int)k)display.fillRect(x,79,114,2,ACC);
    int cy=by+(bottom-by)/2;
    char minusLabel[8],plusLabel[8];snprintf(minusLabel,sizeof minusLabel,"-%u",editStep.load());snprintf(plusLabel,sizeof plusLabel,"+%u",editStep.load());
    fitText(x+2,cy-5,50,minusLabel,WHITE,1,1);
    fitText(x+62,cy-5,50,plusLabel,WHITE,1,1);
}
static void drawPlayBody(){
    display.fillRect(3,169,474,48,JOVI_HEADER);
    // Original authoritative section, key, bar and layer states, no fake meters.
    for(unsigned i=0;i<frame->count&&i<RTAL_PANEL_OPS;i++){
        const auto&o=frame->op[i];if(!o.text)continue;
        if(o.y==136)fitText(8,171,154,o.s,ACC);
        else if(o.y==158&&o.x==4)fitText(168,171,220,o.s,WHITE);
        else if(o.y==158&&o.x==176)fitText(391,171,78,o.s,TEAL,1,2);
        else if(o.y==182)fitText(o.x*2,182,o.w*2,o.s,originalColor(o.color),1,1);
    }
    for(unsigned i=0;i<4;i++){tile(3+i*120,195,114,22,sections[i],frame->section==i,PANEL);if(frame->section_next==i&&frame->section!=i)display.fillRect(3+i*120,195,114,2,TEAL);}
}
// Present the original authoritative text on dedicated status/context surfaces.
static bool instrumentPage(){return frame->page==0||frame->page==1||frame->page==2||frame->page==3||frame->page==6||frame->page==7;}
static void drawInstrumentBody(int top){
    const unsigned p=frame->page;const bool dense=top==136;
    const char *name=p==0?"STRING MACHINE":p==1?"LEAD SYNTH":p==2?"BASS ENGINE":p==3?"RHYTHM SECTION":p==6?"SPATIAL EFFECTS":"ATMOSPHERE / FX";
    display.fillRect(3,top+3,474,217-top,JOVI_HEADER);
    display.fillRect(3,top+3,3,217-top,TEAL);
    fitText(11,top+7,280,name,TEAL);
    // Retain original patch/rhythm/time/status text; map hardware-encoder hints to the TFT labels.
    int y=top+20;
    for(unsigned i=0;i<frame->count&&i<RTAL_PANEL_OPS;i++){
        const auto&o=frame->op[i];if(!o.text||o.y<128||!o.s[0])continue;
        if(p==7&&(o.y==156||o.y==170||o.y==184))continue;
        if(p==3&&(o.y==192||o.y==206))continue;
        if(o.y==200||o.y==220)continue;
        if(y+10>214)break;
        const char* q=o.s;uint16_t color=o.y==136?WHITE:originalColor(o.color);
        if(!strcmp(q,"KEYS PLAY LEAD  SELECT RUN"))q="KEYS: PLAY LEAD / SEL -/+: RUN";
        if(!strncmp(q,"FX+K3/K4",8)){char line[48];snprintf(line,sizeof line,"FX SHIFT: %s",q+9);fitText(11,y,268,line,color);}
        else fitText(11,y,268,q,color);
        y+=12;
    }
    display.fillRect(286,top+7,1,207-top,EDGE);
    fitText(296,top+7,174,"CONTROLS",MUTED);
    if(p==0){fitText(296,top+20,174,"ALGO  /  Voice",WHITE);fitText(296,top+32,174,"FX SHIFT  /  Filter + phaser",WHITE);}
    if(p==1){fitText(296,top+20,174,"ALGO  /  Sound",WHITE);fitText(296,top+32,174,"KEYS  /  Play",WHITE);fitText(296,top+44,174,"FX SHIFT  /  Filter",MUTED);}
    if(p==2){fitText(296,top+20,174,"ALGO  /  Patch",WHITE);const char* hint="KEYS  /  Play";for(unsigned i=0;i<frame->count&&i<RTAL_PANEL_OPS;i++)if(frame->op[i].text&&frame->op[i].y==200){if(strstr(frame->op[i].s,"SEQ TWICE"))hint="STEPS  /  Bass pattern";else if(strstr(frame->op[i].s,"SELECT SEQ"))hint="SEL -/+  /  Sequence";}fitText(296,top+32,174,hint,WHITE);}
    if(p==3){fitText(296,top+20,174,"KEYS  /  Rhythms & parts",WHITE);fitText(296,top+32,174,"OCT -/+  /  Lever A/B",WHITE);fitText(296,top+44,174,"ALGO  /  Rhythm",MUTED);}
    if(p==6){fitText(296,top+20,174,"ALGO  /  Delay time",WHITE);fitText(296,top+32,174,"SEL -/+  /  Hall",WHITE);fitText(296,top+44,174,"FX SHIFT  /  Effects",MUTED);}
    if(p==7){fitText(296,top+20,174,"RISE / FALL / ARC / SPARKLE",WHITE);fitText(296,top+32,174,"DROPS / UP-DN / METAL / BUBBLE",WHITE);fitText(296,top+44,174,"F# GUST / BLACK ONE-SHOTS",MUTED);fitText(296,top+56,174,"KEYS  /  Trigger FX",WHITE);}
    if(p==3&&dense)for(unsigned i=0;i<frame->count&&i<RTAL_PANEL_OPS;i++){const auto&o=frame->op[i];if(o.text&&o.y==116){int x=4+(o.x-5)*2;display.fillRect(x,200,86,16,PANEL);fitText(x,204,86,o.s,originalColor(o.color),1,1);}}
}
static std::atomic<uint32_t> seqTaps{0};
static bool sequencerView(){return !view&&!shift&&frame->sequence.mode!=SEQ_NONE;}
static bool mixerView(){return !view&&frame->page==5&&!shift;}
static unsigned mixPaint(unsigned col){return col<4?(PAINT_K0<<col):PAINT_BODY;}
static void drawMixerMeter(unsigned col){
    const int x=col*80;unsigned peak=frame->mix_peak[rtal_mix_parts[col]];
    display.fillRect(x+62,104,10,57,JOVI_HEADER);
    for(int i=0;i<14;i++){unsigned threshold=(unsigned)(i+1)*100/14;uint16_t c=(peak>=threshold||(i==0&&peak>0))?(i>=13?RED:i>=11?ACC:TEAL):JOVI_DISABLED;display.fillRect(x+63,157-i*4,8,3,c);}
}
static void drawMixerChannel(unsigned col){
    const unsigned p=rtal_mix_parts[col];const int x=col*80;
    static const char *names[]={"LEAD","BASS","STRINGS","DRUMS","FX","MASTER"};
    unsigned level=p<5?frame->mix_level[p]:frame->volume;
    bool mute=p<5&&(frame->mix_mute&(1u<<p)),solo=p<5&&(frame->mix_solo&(1u<<p));
    display.fillRect(x,79,80,141,BG);display.fillRect(x+3,79,74,139,p==5?JOVI_HEADER:PANEL);display.fillRect(x+3,79,74,2,p==5||solo?ACC:EDGE);
    fitText(x+4,80,72,names[p],solo?ACC:(p<5&&(mute||frame->mix_solo))?MUTED:WHITE,1,1);
    char b[8];snprintf(b,sizeof b,"%u",level);fitText(x+4,91,72,b,JOVI_GOLD_LIGHT,1,1);
    // Fader and meter are intentionally separate: level is stored, meter is audio.
    display.fillRect(x+29,104,3,57,EDGE);for(int y=106;y<=158;y+=13)display.fillRect(x+13,y,8,1,EDGE);
    int fy=rtal_mix_fader_y(level);display.fillRect(x+9,fy-3,42,7,mute?MUTED:p==5?ACC:WHITE);display.fillRect(x+11,fy,38,1,EDGE);
    drawMixerMeter(col);
    char dec[8],inc[8];snprintf(dec,sizeof dec,"-%u",editStep.load());snprintf(inc,sizeof inc,"+%u",editStep.load());
    tile(x+3,163,36,21,dec,mixRepeatPart==(int)p&&mixRepeatDir<0);tile(x+41,163,36,21,inc,mixRepeatPart==(int)p&&mixRepeatDir>0);
    if(p<5){tile(x+3,187,36,29,"MUTE",false,mute?RED:PANEL);tile(x+41,187,36,29,"SOLO",solo);}
    else{tile(x+3,187,74,29,"ALL ON");fitText(x+53,93,24,"PRE",MUTED);}
}
static void drawMixer(unsigned parts){for(unsigned c=0;c<6;c++){if(parts&mixPaint(c))drawMixerChannel(c);else if(parts&PAINT_METERS)drawMixerMeter(c);}}
static void drawSequence(){
    const auto &s=frame->sequence;rtal_seq_cell_t cells[24];unsigned n=rtal_seq_cells(&s,cells);
    for(unsigned i=0;i<n;i++){
        const auto &c=cells[i];unsigned a=c.action;char b[24];bool active=false;
        if(a<16||a==255){unsigned slot=s.mode==SEQ_ORDER?i-4:i;
            if(a==255){tile(c.x,c.y,c.w,c.h,"--",false,BG);continue;}
            active=slot==s.cursor;bool playing=slot==s.playing;
            display.fillRect(c.x,c.y,c.w,c.h,active?JOVI_GOLD_DARK:PANEL);
            display.fillRect(c.x,c.y+c.h-2,c.w,2,playing?TEAL:active?ACC:EDGE);if(active&&playing)display.fillRect(c.x,c.y,3,c.h,ACC);
            snprintf(b,sizeof b,"%02u%s",slot+1,playing?" >":"");
            uint16_t lc=active?JOVI_GOLD_LIGHT:(!strcmp(s.label[slot],"REST")||!strcmp(s.label[slot],"END")||!strcmp(s.label[slot],"OFF"))?MUTED:WHITE;
            if(s.mode==SEQ_CHORD){fitText(c.x+4,c.y+7,27,b,playing?TEAL:MUTED);unsigned sz=jovi_text_width(s.label[slot],2)<=81?2:1;fitText(c.x+31,c.y+(c.h-jovi_font_height(sz))/2,81,s.label[slot],lc,sz,1);}
            else {fitText(c.x+2,c.y+1,c.w-4,b,playing?TEAL:MUTED,1,1);fitText(c.x+2,c.y+c.h-12,c.w-4,s.label[slot],lc,1,1);}
            continue;
        }
        if(a>=SEQ_PATTERN&&a<SEQ_PATTERN+4){snprintf(b,sizeof b,"%s %c",s.mode==SEQ_BASS?"PAT":"SEQ",'A'+a-SEQ_PATTERN);active=s.pattern==a-SEQ_PATTERN;}
        else if(a>=SEQ_SECTION&&a<SEQ_SECTION+4){snprintf(b,sizeof b,"%s",sections[a-SEQ_SECTION]);active=s.section==a-SEQ_SECTION;}
        else if(a==SEQ_REST)strcpy(b,"REST + NEXT");
        else if(a==SEQ_TOGGLE){snprintf(b,sizeof b,"%s %s",s.mode==SEQ_ORDER?"ORD":"SONG",s.on?"ON":"OFF");active=s.on;}
        else if(a>=SEQ_ASSIGN&&a<SEQ_ASSIGN+5){if(a==SEQ_ASSIGN)strcpy(b,"END");else snprintf(b,sizeof b,"SET %c",'A'+a-SEQ_ASSIGN-1);}
        else if(a>=SEQ_LAYER&&a<SEQ_LAYER+7){static const char*names[]={"STR","BASS","DRUM","AIR","BASS B","HOLD","TAMB"};snprintf(b,sizeof b,"%s",names[a-SEQ_LAYER]);active=!!(s.flags&(1u<<(a-SEQ_LAYER)));}
        else if(a==SEQ_BARS||a==SEQ_BARS+1){snprintf(b,sizeof b,"%u BAR%s",a-SEQ_BARS+1,a==SEQ_BARS?"":"S");active=s.bars==a-SEQ_BARS+1;}
        else if(a==SEQ_AUDITION)strcpy(b,"AUDITION EVENT");else if(a==SEQ_FX_OFF)strcpy(b,"CLEAR EVENT");else continue;
        tile(c.x,c.y,c.w,c.h,b,active);
    }
    if(s.mode==SEQ_CHORD){fitText(s.bars?244:4,194,s.bars?232:472,"TAP CHORD / EDIT ABOVE",MUTED,1,1);fitText(s.bars?244:4,207,s.bars?232:472,"KEYS: PLAY / REC: SET",MUTED,1,1);}
}
static void drawEditor(unsigned parts){
    if(mixerView()){drawMixer(parts);return;}
    bool cards=rtal_knob_read(frame,0,shift).valid;
    int bottom=cards?rtal_celestial_knob_bottom(frame->page):136;
    if(parts&PAINT_K_ALL){
        if(!cards){display.fillRect(0,79,480,57,BG);drawOriginalRegion(false,false);}
        else {for(unsigned k=0;k<4;k++)if(parts&(PAINT_K0<<k)){display.fillRect(k*120,79,3,bottom-79,BG);display.fillRect(k*120+117,79,3,bottom-79,BG);drawKnob(k,rtal_knob_read(frame,k,shift));}}
    }
    if(parts&PAINT_BODY){display.fillRect(0,bottom,480,220-bottom,BG);
        if(sequencerView())drawSequence();else if(frame->page==11)drawPlayBody();else if(cards&&instrumentPage()&&!shift)drawInstrumentBody(bottom);else {drawOriginalRegion(true,cards);if(frame->page==3&&cards){for(unsigned i=0;i<frame->count&&i<RTAL_PANEL_OPS;i++){const auto&o=frame->op[i];if(o.text&&o.y==116)fitText(o.x*2,210,o.w*2,o.s,originalColor(o.color),1,o.center);}}}
    }
}
static void drawKeys(){display.fillRect(3,79,474,19,JOVI_HEADER);static const char*notes[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};text(5,83,"VIRTUAL KEYS / PAGE CONTEXT",ACC);for(int i=0;i<27;i++){int n=29+i+12*frame->oct;char b[10];snprintf(b,sizeof b,"%s%d",notes[n%12],n/12-1);tile(2+(i%14)*34,101+(i/14)*50,33,47,b,key==i||frame->leds[14+i]==1); }text(6,205,"DRUMS: RHYTHM / PARTS: FX / STEPS: NOTE ENTRY",MUTED);}
static void drawLib(){
    char b[80],name[24];
    if(libAction==4||libAction==5){
        snprintf(b,sizeof b,"%s U%03u",libAction==4?"RENAME":"SAVE AS",libSlot);text(6,80,b,ACC);
        display.fillRect(4,92,472,19,PANEL);fitText(8,97,464,libEdit,WHITE,1);
        for(unsigned i=0;i<sizeof(libKeys)-1;i++){char k[2]={libKeys[i],0};int x=3+(i%10)*48,y=114+(i/10)*19;tile(x,y,45,17,k);}
        tile(3,192,114,25,"BACKSPACE");tile(123,192,114,25,"CLEAR");tile(243,192,114,25,"CANCEL");tile(363,192,114,25,"OK",false,GREEN);return;
    }
    tile(3,78,100,22,"FACTORY",!libUser);tile(107,78,100,22,"USER",libUser);
    snprintf(b,sizeof b,"%u/128  %s",jovi_lib_count(),libStatus());fitText(212,85,265,b,ACC,1,2);
    if(!libUser){tile(211,78,130,22,"P00 - P15",factoryPage==0);tile(345,78,132,22,"P16 - P31",factoryPage==1);for(unsigned i=0;i<16;i++){unsigned n=factoryPage*16+i;int x=3+(i%4)*120,y=102+(i/4)*29;bool active=frame->setup==n;display.fillRect(x,y,116,27,active?JOVI_GOLD_DARK:PANEL);display.fillRect(x,y,3,27,active?ACC:EDGE);snprintf(b,sizeof b,"P%02u",n);text(x+4,y+3,b,ACC);fitText(x+4,y+15,108,rtal_setup_name(n),WHITE);}return;}
    for(unsigned i=0;i<8;i++){unsigned n=libPage*8+i;bool used=jovi_lib_name(n,name),sel=n==libSlot;int x=3+(i%4)*120,y=102+(i/4)*28;display.fillRect(x,y,116,26,sel?JOVI_GOLD_DARK:PANEL);display.fillRect(x,y,3,26,sel?ACC:EDGE);snprintf(b,sizeof b,"U%03u%s",n,frame->setup==JOVI_FACTORY+n?" *":"");text(x+4,y+3,b,used?ACC:MUTED);fitText(x+4,y+14,108,used?name:"EMPTY",used?WHITE:MUTED);}
    if(libAction==1||libAction==2){snprintf(b,sizeof b,"%s U%03u?",libAction==1?"OVERWRITE":"DELETE",libSlot);fitText(5,166,260,b,ACC);tile(276,160,95,25,"CANCEL");tile(376,160,101,25,"CONFIRM",false,RED);}
    else if(libAction==3){snprintf(b,sizeof b,"COPY U%03u -> U%03u",libSource,libSlot);fitText(5,166,260,b,ACC);tile(276,160,95,25,"CANCEL");tile(376,160,101,25,"COPY",false,GREEN);}
    else{const char* actions[]={"LOAD","SAVE","COPY","RENAME","DELETE"};for(unsigned i=0;i<5;i++)tile(3+i*96,160,93,25,actions[i],false,i==4?RED:PANEL);}
    tile(3,188,93,29,"< PAGE");tile(384,188,93,29,"PAGE >");snprintf(b,sizeof b,"PAGE %u/16   U%03u",libPage+1,libSlot);fitText(100,196,280,b,WHITE,1,1);
}
static bool libSend(const char*s){if(rtal_host_library_send(s)){events++;return true;}return false;}
static void libNameEdit(unsigned action,const char *name){libAction=action;snprintf(libEdit,sizeof libEdit,"%.23s",name);dirty|=PAINT_BODY;}
static void libraryTouch(int x,int y){
    char cmd[80],name[24];
    if(libAction==4||libAction==5){
        if(y>=114&&y<190){unsigned i=(unsigned)((y-114)/19)*10+(unsigned)x/48;unsigned n=strlen(libEdit);if(i<sizeof(libKeys)-1&&n<23){libEdit[n]=libKeys[i];libEdit[n+1]=0;}}
        else if(y>=192&&y<217){unsigned n=strlen(libEdit);if(x<120){if(n)libEdit[n-1]=0;}else if(x<240)libEdit[0]=0;else if(x<360)libAction=0;else if(n){snprintf(cmd,sizeof cmd,"%s %u %s",libAction==4?"@RENAME":"@SAVEAS",libSlot,libEdit);if(libSend(cmd))libAction=0;}}
        dirty|=PAINT_BODY;return;
    }
    if(y>=78&&y<100&&x<207){libUser=x>=107;libAction=0;dirty|=PAINT_BODY;return;}
    if(!libUser){if(y>=78&&y<100&&x>=211){factoryPage=x>=345;dirty|=PAINT_BODY;return;}if(y>=102&&y<218){unsigned i=((y-102)/29)*4+x/120;if(i<16){push(RTAL_LIBRARY,0,factoryPage*16+i);view=0;dirty=PAINT_ALL;}}return;}
    if(y>=102&&y<158){unsigned n=libPage*8+((y-102)/28)*4+x/120;if(n<128){libSlot=n;if(libAction!=3)libAction=0;}}
    else if(y>=188&&y<217){if(x<96&&libPage)libPage--;else if(x>=384&&libPage<15)libPage++;libSlot=libPage*8;if(libAction!=3)libAction=0;}
    else if(y>=160&&y<185&&!jovi_lib_busy()){
        bool used=jovi_lib_name(libSlot,name);
        if(libAction==1||libAction==2||libAction==3){if(x>=276&&x<373)libAction=0;else if(x>=376){if(libAction==1){push(RTAL_LIBRARY,1,libSlot);libAction=0;}else if(libAction==2){push(RTAL_LIBRARY,2,libSlot);libAction=0;}else if(!used&&libSlot!=libSource){snprintf(cmd,sizeof cmd,"@COPY %u %u",libSource,libSlot);if(libSend(cmd))libAction=0;}}}
        else {unsigned a=x/96;
            if(a==0&&used){push(RTAL_LIBRARY,0,libSlot+JOVI_FACTORY);view=0;dirty=PAINT_ALL;}
            else if(a==1&&jovi_lib_online()&&!frame->running){if(used)libAction=1;else libNameEdit(5,frame->name);}
            else if(a==2&&used&&jovi_lib_online()&&!frame->running){libSource=libSlot;libAction=3;}
            else if(a==3&&used&&jovi_lib_online()&&!frame->running)libNameEdit(4,name);
            else if(a==4&&used&&frame->setup!=JOVI_FACTORY+libSlot&&jovi_lib_online()&&!frame->running)libAction=2;
        }
    }
    dirty|=PAINT_BODY;
}
static void drawSystem(){
    char b[80];display.fillRect(3,78,474,63,JOVI_HEADER);text(8,82,"SYSTEM / " RTAL_VERSION,ACC,2);
    snprintf(b,sizeof b,"44.1 kHz / 256   WORK MAX %lu us   LATE %lu",(unsigned long)frame->work_max,(unsigned long)frame->late);text(8,104,b);
    snprintf(b,sizeof b,"VOICE DENIED %lu    PANEL OVERFLOW %lu",(unsigned long)frame->denied,(unsigned long)frame->overflow);text(8,116,b);
    snprintf(b,sizeof b,"MASTER VOLUME %u%%",frame->volume);text(8,128,b,ACC);
    snprintf(b,sizeof b,"EDIT STEP %u / %s",editStep.load(),stepStatus());text(8,141,b,ACC);
    for(unsigned i=0;i<4;i++){snprintf(b,sizeof b,"%u",rtal_step_options[i]);tile(4+i*119,151,115,28,b,editStep.load()==rtal_step_options[i]);}
    tile(4,185,82,30,"VOL -");tile(90,185,82,30,"VOL +");tile(176,185,110,30,"KEYS OFF");tile(290,185,186,30,"MIDI");
}
static const char* midiParts[]={"LEAD","BASS","STRINGS","DRUMS","FX"};
static void drawMidi(){
    uint32_t c=rtal_host_midi_config();char b[80];unsigned base=jovi_base(c)+1;
    display.fillRect(3,78,474,33,JOVI_HEADER);text(8,81,RTAL_USB_MIDI?"MIDI / DIN + USB":"MIDI / DIN",ACC,2);
    snprintf(b,sizeof b,"CHANNELS  %u LEAD / %u BASS / %u STR / %u DR / %u FX",base,base+1,base+2,base+3,base+4);fitText(6,102,468,b);
    tile(4,114,64,28,"CH -");tile(72,114,64,28,"CH +");
    tile(140,114,104,28,"INT",jovi_clock_mode(c)==0);tile(248,114,112,28,"EXT DIN",jovi_clock_mode(c)==1);tile(364,114,112,28,RTAL_USB_MIDI?"EXT USB":"USB OFF",jovi_clock_mode(c)==2);
    if(jovi_cc(c)==127)snprintf(b,sizeof b,"LEARN: %s / UNASSIGNED",midiParts[jovi_target(c)]);else snprintf(b,sizeof b,"LEARN: %s / CC%u CH%u %s",midiParts[jovi_target(c)],jovi_cc(c),jovi_learn_ch(c)+1,jovi_learn_port(c)?"USB":"DIN");
    fitText(6,147,468,b,ACC);
    for(unsigned i=0;i<5;i++){char part[16];snprintf(part,sizeof part,"%s%s",midiParts[i],rtal_host_learn_get(i)!=JOVI_LEARN_EMPTY?" *":"");tile(4+i*95,158,92,25,part,jovi_target(c)==i);}
    tile(4,187,154,29,rtal_host_midi_armed()?"MOVE CC NOW":"LEARN",rtal_host_midi_armed());tile(162,187,104,29,"CLEAR");tile(270,187,206,29,"MIDI PANIC",false,RED);
}
static void drawIdentity(){
    fitText(5,0,155,RTAL_BRAND,MUTED);display.logoText(5,9,RTAL_PRODUCT,WHITE,2);
    display.drawLine(146,19,161,5,TEAL);display.fillCircle(153,12,4,ACC);
    display.drawLine(164,2,164,22,EDGE);
}
// All name/status coordinates are local to the header; the SYSTEM hit box is unchanged.
static constexpr int NAME_X=169,NAME_W=167,STATUS_X=341,STATUS_W=64;
static bool wrapProgramName(const char*name,unsigned sz,char*first,char*second){
    unsigned n=0,lastSpace=0;int width=0;
    while(name[n]&&n<39){int a=jovi_glyph(sz,(unsigned char)name[n]).advance;if(width+a>NAME_W)break;if(name[n]==' ')lastSpace=n;width+=a;n++;}
    if(lastSpace&&jovi_text_width(name+lastSpace+1,sz)<=NAME_W)n=lastSpace;
    const char*tail=name+n;while(*tail==' ')tail++;
    if(!n||jovi_text_width(tail,sz)>NAME_W)return false;
    memcpy(first,name,n);first[n]=0;snprintf(second,40,"%s",tail);return true;
}
static void drawProgramName(const char*name){
    // P09 BLUE ATMOSPHERE uses native font 5 (12 px, 151 px wide).
    // All factory and user names keep this exact size; never auto-enlarge.
    constexpr unsigned sz=5;
    if(jovi_text_width(name,sz)<=NAME_W){fitText(NAME_X,7,NAME_W,name,WHITE,sz);return;}
    char first[40]={},second[40]={};
    if(wrapProgramName(name,sz,first,second)){
        fitText(NAME_X,0,NAME_W,first,WHITE,sz);fitText(NAME_X,12,NAME_W,second,WHITE,sz);return;
    }
    // Extremely wide user name: bounded ellipsis, never change the font.
    char clipped[40]={};unsigned n=0;int width=0;
    while(name[n]&&n<35){int a=jovi_glyph(sz,(unsigned char)name[n]).advance;if(width+a+jovi_text_width("...",sz)>NAME_W)break;width+=a;clipped[n]=name[n];n++;}
    memcpy(clipped+n,"...",4);fitText(NAME_X,7,NAME_W,clipped,WHITE,sz);
}
// Footer layout is deliberately shared by paint and touch dispatch.
enum FooterAction { FT_START,FT_STOP,FT_PREV,FT_NEXT,FT_SEL_MINUS,FT_SEL_PLUS,FT_ALGO_MINUS,FT_ALGO_PLUS,FT_REC,FT_SELECT,FT_REST,FT_OCT_MINUS,FT_OCT_PLUS,FT_FX,FT_KEYS,FT_LIB };
static const char* footerNames[]={"START","STOP","< PREV","NEXT >","SEL -","SEL +","ALGO -","ALGO +","REC","SELECT","REST/OFF","OCT -","OCT +","FX SHIFT","KEYS","LIB"};
static int footerHit(int x,int y){if(x<0||x>=480||y<220||y>=272)return -1;if(y==244||y==245||y>=270)return -1;return (y>=246?8:0)+x/60;}
static void draw(unsigned parts){
    char b[90];
    if(parts==PAINT_ALL)display.fillScreen(BG);
    if(parts&PAINT_HEADER){
        display.fillRect(0,0,480,25,JOVI_HEADER);drawIdentity();
        if(frame->setup<JOVI_FACTORY)snprintf(b,sizeof b,"P%02u %.23s%s",frame->setup,frame->name,frame->pending?" *":"");else snprintf(b,sizeof b,"U%03u %.23s%s",frame->setup-JOVI_FACTORY,frame->name,frame->pending?" *":"");
        drawProgramName(b);snprintf(b,sizeof b,"%u BPM",frame->tempo);fitText(STATUS_X,1,STATUS_W,b,ACC,1,2);
        fitText(STATUS_X,13,STATUS_W,frame->bench?"BENCH":frame->running?"RUNNING":"STOPPED",frame->running?TEAL:MUTED,1,2);
        tile(410,1,67,22,"SYSTEM",view>=3);
    }
    if(parts&PAINT_TABS){display.fillRect(0,25,480,54,BG);for(unsigned i=0;i<12;i++){
        int x=2+(i%6)*80,y=25+(i/6)*26;bool active=frame->page==pages[i]&&!view;
        tile(x,y,77,24,tabs[i],active,i<6?JOVI_HEADER:PANEL);
    }}
    if(view){if(parts&PAINT_BODY){display.fillRect(0,77,480,143,BG);if(view==1)drawKeys();else if(view==2)drawLib();else if(view==3)drawSystem();else drawMidi();}}
    else drawEditor(parts);
    if(parts&PAINT_FOOTER){
        display.fillRect(0,220,480,52,BG);
        for(int i=0;i<16;i++){
            bool active=(i==FT_FX&&shift)||(i==FT_KEYS&&view==1)||(i==FT_SELECT&&frame->leds[HB_BTN_SEL]==1)||(i==FT_LIB&&view==2);
            uint16_t color=i==FT_START?GREEN:i==FT_STOP?RED:i==FT_REC&&frame->leds[HB_BTN_REC]==1?RED:i==FT_LIB?JOVI_GOLD_DARK:i<4?JOVI_HEADER:PANEL;
            const char *label=footerNames[i];
            if(!view&&frame->page==3){if(i==FT_OCT_MINUS)label="LEVER A";else if(i==FT_OCT_PLUS)label="LEVER B";}
            if(!view&&frame->sequence.mode==SEQ_BASS){if(i==FT_OCT_MINUS)label="UNDO";else if(i==FT_OCT_PLUS)label="COPY";}
            if(!view&&frame->sequence.mode==SEQ_ORDER){if(i==FT_OCT_MINUS)label="UNDO";else if(i==FT_OCT_PLUS){label="--";color=BG;}}
            tile(2+(i%8)*60,220+(i/8)*26,57,24,label,active,color);
        }
        if(frame->running)display.fillRect(4,240,53,2,TEAL);
        if(frame->leds[HB_BTN_REC]==1)display.fillRect(4,266,53,2,WHITE);
    }
}
static void drawSplash(){
    display.fillScreen(BG);
    // Simple original Jupiter emblem drawn from primitives, no image asset/RAM.
    display.drawLine(150,112,330,43,EDGE);display.drawLine(150,113,330,44,ACC);
    display.fillCircle(240,78,26,ACC);display.fillRect(217,70,46,4,JOVI_GOLD_DARK);display.fillRect(215,80,50,5,JOVI_GOLD_DARK);display.fillRect(222,90,36,3,JOVI_GOLD_DARK);
    display.fillCircle(160,108,3,WHITE);display.fillCircle(193,96,4,JOVI_GOLD_LIGHT);display.fillCircle(287,60,4,WHITE);display.fillCircle(320,48,3,JOVI_GOLD_LIGHT);
    fitText(0,122,480,RTAL_BRAND,MUTED,1,1);
    display.logoText((480-jovi_logo_width(RTAL_PRODUCT,3))/2,145,RTAL_PRODUCT,JOVI_GOLD_LIGHT,3);
    display.fillRect(120,176,240,2,ACC);
    fitText(0,190,480,"ELECTRONIC MUSIC WORKSTATION",WHITE,1,1);
    fitText(0,207,480,RTAL_VERSION " / CELESTIAL PROFESSIONAL",MUTED,1,1);
    fitText(0,238,480,"INITIALIZING / SD LIBRARY",WHITE,1,1);
}
static unsigned changedParts(const rtal_panel_frame_t *a,const rtal_panel_frame_t *b){
    if(!a->seq||a->page!=b->page||a->setup!=b->setup)return PAINT_ALL;
    unsigned p=0;
    if(a->tempo!=b->tempo||a->pending!=b->pending||a->bench!=b->bench||a->running!=b->running||memcmp(a->name,b->name,sizeof a->name))p|=PAINT_HEADER;
    if(a->sequence.mode!=b->sequence.mode||a->running!=b->running||a->leds[HB_BTN_REC]!=b->leds[HB_BTN_REC]||a->leds[HB_BTN_SEL]!=b->leds[HB_BTN_SEL])p|=PAINT_FOOTER;
    if(view==1){if(a->oct!=b->oct||memcmp(a->leds,b->leds,sizeof a->leds))p|=PAINT_BODY;}
    else if(view==3){if(a->volume!=b->volume||a->work_max!=b->work_max||a->late!=b->late||a->denied!=b->denied||a->overflow!=b->overflow)p|=PAINT_BODY;}
    else if(mixerView()){
        if((a->mix_solo==0)!=(b->mix_solo==0))p|=PAINT_K_ALL|PAINT_BODY;
        for(unsigned col=0;col<6;col++){unsigned part=rtal_mix_parts[col];
            if(part==5?a->volume!=b->volume:(a->mix_level[part]!=b->mix_level[part]||((a->mix_mute^b->mix_mute)&(1u<<part))||((a->mix_solo^b->mix_solo)&(1u<<part))))p|=mixPaint(col);
            else if(a->mix_peak[part]!=b->mix_peak[part])p|=PAINT_METERS;
        }
    }
    else if(!view){
        if(!shift&&(a->sequence.mode||b->sequence.mode)){
            if(memcmp(&a->sequence,&b->sequence,sizeof a->sequence))p|=PAINT_BODY;
        }else if(!rtal_knob_region_equal(a,b,1)||(b->page==3&&!rtal_knob_region_equal(a,b,0))||a->section!=b->section||a->section_next!=b->section_next)p|=PAINT_BODY;
        auto old0=rtal_knob_read(a,0,shift),new0=rtal_knob_read(b,0,shift);
        if(old0.valid!=new0.valid)p|=PAINT_K_ALL;
        else if(!new0.valid){if(!rtal_knob_region_equal(a,b,0))p|=PAINT_K_ALL;}
        else for(unsigned k=0;k<4;k++){
            auto old=rtal_knob_read(a,k,shift),cur=rtal_knob_read(b,k,shift);
            if(old.valid!=cur.valid||old.enabled!=cur.enabled||old.bar!=cur.bar||old.color!=cur.color||old.bar_color!=cur.bar_color||strcmp(old.label,cur.label)||strcmp(old.value,cur.value))p|=PAINT_K0<<k;
        }
    }
    return p;
}
static bool sendKnob(int k,int d,bool units=false){if(k<0||k>=4||!d||pending)return false;if(!push(units?RTAL_PARAM_STEP:RTAL_ENCODER,(HB_ENC_KNOB1+k)|(gestureShift?128:0),d))return false;knobTicks+=(unsigned)abs(d);return true;}
static bool gestureValid(){return frame->seq&&!frame->bench&&!view&&frame->page==gesturePage&&frame->setup==gestureSetup&&shift==gestureShift;}
static void repeatAction(int r){if(r==1||r==2)push(RTAL_ENCODER,HB_ENC_PRESETS,r==1?-1:1);else if(r>=3&&r<=6)push(RTAL_ENCODER,r<=4?HB_ENC_SELECT:HB_ENC_ALGORITHM,(r&1)?-1:1);}
static void touchDown(int x,int y){if(pending||releaseNeeded||!frame->seq)return;if(frame->bench){if(footerHit(x,y)==FT_STOP)push(RTAL_TRANSPORT,0);return;}if(y<25){if(x>=410){view=view>=4?3:view==3?0:3;dirty=PAINT_ALL;}return;}if(y<77){unsigned i=(y>=51?6:0)+x/80;if(i<12){if(push(RTAL_PAGE,pages[i])){awaitPage=pages[i];pageRequest=millis();}if(view||shift)dirty=PAINT_ALL;view=0;shift=false;}return;}
if(y>=220){int i=footerHit(x,y);if(i<0)return;
 if(i>=FT_PREV&&i<=FT_ALGO_PLUS){repeat=i-FT_PREV+1;repeatAction(repeat);nextRepeat=millis()+500;return;}
 switch(i){case FT_START:push(RTAL_TRANSPORT,1);break;case FT_STOP:push(RTAL_TRANSPORT,0);break;case FT_REC:push(RTAL_BUTTON,HB_BTN_REC);break;case FT_SELECT:push(RTAL_BUTTON,HB_BTN_SEL);break;case FT_REST:push(RTAL_BUTTON,HB_BTN_ARP);break;case FT_OCT_MINUS:push(RTAL_BUTTON,HB_BTN_OCT_DOWN);break;case FT_OCT_PLUS:push(RTAL_BUTTON,HB_BTN_OCT_UP);break;case FT_FX:shift=!shift;view=0;dirty=PAINT_ALL;break;case FT_KEYS:view=view==1?0:1;dirty=PAINT_ALL;break;case FT_LIB:if(view==2){view=0;libAction=0;}else{view=2;libAction=0;libUser=frame->setup>=JOVI_FACTORY;if(!libUser)factoryPage=frame->setup/16;if(libUser){libSlot=frame->setup-JOVI_FACTORY;libPage=libSlot/8;}}dirty=PAINT_ALL;break;}return;}
if(view==1&&y>=101&&y<201){int i=(y>=151?14:0)+x/34;if(x<476&&i<27){key=i;push(RTAL_KEY,i,100);dirty|=PAINT_BODY;}return;}
if(view==2){libraryTouch(x,y);return;}
if(view==3){unsigned v=rtal_step_hit(x,y);if(v){editStep.store(v);stepSaveError.store(false);dirty|=PAINT_BODY;return;}}
if(view==3&&y>=185&&y<215){if(x<176){int v=(int)frame->volume+(x<90?-5:5);push(RTAL_VOLUME,0,v<0?0:v>100?100:v);}else if(x<290)push(RTAL_RELEASE,0);else{view=4;dirty=PAINT_ALL;}return;}
if(view==4){uint32_t c=rtal_host_midi_config();if(y>=114&&y<142){if(x<140){int b=(int)jovi_base(c)+1+(x<72?-1:1);if(b>=1&&b<=12)push(RTAL_MIDI_CONFIG,0,b);}else push(RTAL_MIDI_CONFIG,1,x<248?0:x<364?1:2);}else if(y>=158&&y<183){unsigned i=x/95;if(i<5)push(RTAL_MIDI_CONFIG,2,i);}else if(y>=187&&y<216)push(RTAL_MIDI_CONFIG,x<162?3:x<270?4:5);dirty|=PAINT_BODY;return;}
if(mixerView()){if(awaitPage>=0)return;unsigned part=0;unsigned action=rtal_mix_hit(x,y,&part);
    if(action==MIX_HIT_FADER){gestureSetup=frame->setup;mixDrag=(int)part;mixLast=rtal_mix_fader_value(y);if(push(RTAL_MIX,part,mixLast))mixFaders++;}
    else if(action==MIX_HIT_MINUS||action==MIX_HIT_PLUS){gestureSetup=frame->setup;mixRepeatPart=(int)part;mixRepeatDir=action==MIX_HIT_MINUS?-1:1;dirty|=mixDirtyPart(part);if(push(RTAL_MIX,8+part,mixRepeatDir*(int)editStep.load()))mixSteps++;nextRepeat=millis()+RTAL_KNOB_REPEAT_DELAY;}
    else if(action==MIX_HIT_MUTE){if(push(RTAL_MIX,16+part))mixSwitches++;}
    else if(action==MIX_HIT_SOLO){if(push(RTAL_MIX,24+part))mixSwitches++;}
    else if(action==MIX_HIT_ALL){if(push(RTAL_MIX,32))mixSwitches++;}
    return;
}
if(sequencerView()&&y>=136){if(awaitPage<0){int a=rtal_seq_hit(&frame->sequence,x,y);if(a>=0&&push(RTAL_SEQUENCE,(uint8_t)a,(int16_t)((frame->setup<<4)|frame->page)))seqTaps++;}return;}
if(!view&&frame->page==11&&y>=195&&y<218){push(RTAL_SECTION,x/120);return;}
if(!view&&awaitPage<0){int direction=0,k=rtal_celestial_hit(frame->page,x,y,&direction);if(k<0||!rtal_knob_read(frame,k,shift).enabled)return;
    gesturePage=frame->page;gestureSetup=frame->setup;gestureShift=shift;
    dirty|=PAINT_K0<<k;
    if(direction){knobRepeat=k;knobDir=direction;if(sendKnob(k,direction*(int)editStep.load(),true))knobTaps++;nextRepeat=millis()+RTAL_KNOB_REPEAT_DELAY;}
    else{drag=k;rtal_knob_drag_begin(&dragState,x,y);}
}}
static void maxSet(std::atomic<uint32_t>&a,uint32_t v){if(v>a.load())a.store(v);}
// Sampling owns Wire exclusively after gtBegin(). GUI/gesture state and
// framebuffer remain single-owner; no mutex held over I2C, QSPI or drawing.
static void sampleTouch(uint32_t now){
    if(!touchOK||now-lastPoll<12)return;
    if(lastPoll)maxSet(pollMax,now-lastPoll);lastPoll=now;
    int x=0,y=0;int st=gtPoll(x,y);
    if(st==-2)readErrors++;
    if(st!=-1)touchQueue.push({now,(int16_t)x,(int16_t)y,(int8_t)st});
}
static void pollTask(void*){
    uint32_t lastStack=0;
    for(;;){
        uint32_t now=millis();sampleTouch(now);
        if(now-lastStack>=1000){lastStack=now;pollStackFree.store((uint32_t)uxTaskGetStackHighWaterMark(nullptr));}
        uint32_t elapsed=millis()-lastPoll;
        auto ticks=pdMS_TO_TICKS(elapsed<12?12-elapsed:1);
        vTaskDelay(ticks?ticks:1); // avoid a new 1 kHz polling-task wakeup
    }
}
static void consumeTouch(const RtalTouchSample &s,uint32_t now){
    maxSet(dispatchMax,now-s.ms);
    if(resyncContact){if(s.status==0)resyncContact=false;else if(s.status==1)resyncSince=now;return;}
    if(s.status>=0){lastGood=s.ms;
        if(s.status==0){if(held)endTouch();}
        else if(!held){held=true;touchDown(s.x,s.y);}
        else if(mixDrag>=0||mixRepeatPart>=0){
            if(!mixerView()||frame->bench||frame->setup!=gestureSetup)endMixGesture();
            else if(mixDrag>=0&&!pending){int v=rtal_mix_fader_value(s.y);if(v!=mixLast&&push(RTAL_MIX,mixDrag,v)){mixLast=v;mixFaders++;}}
            else if(mixRepeatPart>=0){unsigned p=0;unsigned action=rtal_mix_hit(s.x,s.y,&p);if((int)p!=mixRepeatPart||action!=(mixRepeatDir<0?MIX_HIT_MINUS:MIX_HIT_PLUS))endMixGesture();}
        }
        else if((drag>=0||knobRepeat>=0)&&!gestureValid()){clearKnobGesture();}
        else if(drag>=0&&!pending){int d=rtal_knob_drag_delta(&dragState,s.x,s.y);if(d&&sendKnob(drag,d)){rtal_knob_drag_commit(&dragState,d);knobDrags++;}}
        else if(knobRepeat>=0){int dir=0;int k=rtal_celestial_hit(frame->page,s.x,s.y,&dir);if(k!=knobRepeat||dir!=knobDir)clearKnobGesture();}
    }else if(held&&now-lastGood>180){endTouch();touchTimeout++;}
}
static void serviceInput(uint32_t now){
    retryEvent();
    uint32_t drops=touchQueue.drops();
    if(drops!=seenDrops){seenDrops=drops;touchQueue.discard();endTouch();resyncContact=true;resyncSince=now;inputResync++;}
    RtalTouchSample s;
    for(unsigned i=0;i<16&&touchQueue.pop(s);i++)consumeTouch(s,millis());
    now=millis();
    if(resyncContact&&now-resyncSince>1000)resyncContact=false;
    if(held&&now-lastGood>1000){endTouch();touchTimeout++;}
    if(held&&mixRepeatPart>=0&&!pending&&mixerView()&&!frame->bench&&frame->setup==gestureSetup&&now-lastGood<=RTAL_KNOB_CONTACT_MS&&(int32_t)(now-nextRepeat)>=0){if(push(RTAL_MIX,8+mixRepeatPart,mixRepeatDir*(int)editStep.load()))mixRepeats++;nextRepeat=now+RTAL_KNOB_REPEAT_MS;}
    if(held&&knobRepeat>=0&&!pending&&gestureValid()&&now-lastGood<=RTAL_KNOB_CONTACT_MS&&(int32_t)(now-nextRepeat)>=0){if(sendKnob(knobRepeat,knobDir*(int)editStep.load(),true))knobRepeats++;nextRepeat=now+RTAL_KNOB_REPEAT_MS;}
    if(held&&repeat&&!pending&&now-lastGood<=RTAL_KNOB_CONTACT_MS&&(int32_t)(now-nextRepeat)>=0){repeatAction(repeat);nextRepeat=now+180;}
}
// Prefer edited card, then header/navigation, then remaining regions. On
// non-card pages the whole original upper region is one indivisible slice.
static unsigned choosePaint(unsigned flags){
    if(!flags)return 0;
    if(view){if(flags&PAINT_HEADER)return PAINT_HEADER;if(flags&PAINT_TABS)return PAINT_TABS;if(flags&PAINT_BODY)return PAINT_BODY;if(flags&PAINT_FOOTER)return PAINT_FOOTER;return flags&(PAINT_K_ALL|PAINT_METERS);}
    unsigned cards=flags&PAINT_K_ALL;
    if(mixerView()&&(mixRepeatPart>=0||mixDrag>=0)){unsigned priority=mixDirtyPart(mixRepeatPart>=0?mixRepeatPart:mixDrag);if(flags&priority)return priority;}
    if(cards){int k=drag>=0?drag:knobRepeat;if(k>=0&&(cards&(PAINT_K0<<k)))return PAINT_K0<<k;}
    if(flags&PAINT_HEADER)return PAINT_HEADER;
    if(flags&PAINT_TABS)return PAINT_TABS;
    if(cards){if(!mixerView()&&!rtal_knob_read(frame,0,shift).valid)return cards;return cards&(~cards+1u);}
    if(flags&PAINT_BODY)return PAINT_BODY;
    if(flags&PAINT_FOOTER)return PAINT_FOOTER;return flags&PAINT_METERS;
}
static void task(void*){
    // Higher than GUI (3), lower than the audio worker (20). Fallback
    // preserves operation if internal RAM is insufficient for the new task.
    if(touchOK&&xTaskCreatePinnedToCore(pollTask,"jovi_gt911",4096,nullptr,4,nullptr,0)==pdPASS)pollSeparate.store(1);
    uint32_t lastPaint=0,lastFrameAt=0;bool batch=false;const char* lastStepStatus=nullptr;uint32_t lastMidiConfig=0xffffffffu;unsigned lastMidiArm=2,lastLibRevision=0xffffffffu;
    for(;;){
        uint32_t now=millis();
        if(!pollSeparate.load())sampleTouch(now);
        if(awaitPage>=0&&(frame->page==awaitPage||now-pageRequest>750||frame->bench))awaitPage=-1;
        serviceInput(now);
        if(incoming){
            incoming->seq=frame->seq;
            if(rtal_host_panel_read(incoming)){
                unsigned changed=changedParts(frame,incoming);
                auto *old=frame;frame=incoming;incoming=old;lastFrameAt=millis();
                if(changed)dirty|=changed;else unchanged++;
                if(frame->bench&&held)endTouch();
                if(awaitPage==frame->page)awaitPage=-1;
            }
        }else if(rtal_host_panel_read(frame)){lastFrameAt=millis();dirty=PAINT_ALL;if(frame->bench&&held)endTouch();}
        uint32_t mc=rtal_host_midi_config();unsigned ma=rtal_host_midi_armed();if(mc!=lastMidiConfig||ma!=lastMidiArm){lastMidiConfig=mc;lastMidiArm=ma;if(view==4)dirty|=PAINT_BODY;}
        unsigned lr=jovi_lib_revision();if(lr!=lastLibRevision){lastLibRevision=lr;if(view==2)dirty|=PAINT_BODY;}
        const char* status=stepStatus();
        if(status!=lastStepStatus){lastStepStatus=status;if(view==3)dirty|=PAINT_BODY;}
        stepSaveIdle.store(frame->seq&&(uint32_t)(millis()-lastFrameAt)<=600&&!frame->running&&!frame->bench&&!held&&!pending&&!releaseNeeded);
        // A logical batch may span several iterations. Unlike FIX0, a
        // pending LCD strip never blocks a new paint: canvas and QSPI still
        // use the same owner, and round-robin flushing sends the latest strip.
        if(!batch&&dirty&&frame->seq&&now-lastPaint>=40){batch=true;lastPaint=now;updates++;if(dirty==PAINT_ALL)fullPaints++;else partialPaints++;}
        if(batch&&dirty&&frame->seq){
            unsigned parts=choosePaint(dirty);dirty&=~parts;
            uint32_t t=esp_timer_get_time();draw(parts);uint32_t elapsed=(uint32_t)esp_timer_get_time()-t;
            maxSet(renderMax,elapsed);maxSet(paintSliceMax,elapsed);paintSlices++;
            if(!dirty)batch=false;
        }else if(batch&&!dirty)batch=false;
        now=millis();if(!pollSeparate.load())sampleTouch(now);serviceInput(now);
        uint32_t t=esp_timer_get_time();if(display.flushOne(lcd))maxSet(flushMax,(uint32_t)esp_timer_get_time()-t);vTaskDelay(1);
    }
}
bool rtal_touch_begin(){pinMode(RTAL_LCD_BL,OUTPUT);digitalWrite(RTAL_LCD_BL,LOW);rtalLcdHardwareReset();lcdOK=lcd.begin(RTAL_LCD_HZ);if(lcdOK)lcd.fillScreen(0);touchOK=gtBegin();if(!lcdOK||!display.begin())return false;drawSplash();while(display.pending())display.flushOne(lcd);digitalWrite(RTAL_LCD_BL,HIGH);delay(RTAL_SPLASH_HOLD_MS);frame=(rtal_panel_frame_t*)heap_caps_calloc(1,sizeof *frame,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#if RTAL_GUI_SKIP_UNCHANGED
if(frame)incoming=(rtal_panel_frame_t*)heap_caps_calloc(1,sizeof *incoming,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
compareEnabled=incoming!=nullptr;
#endif
return frame&&rtal_host_panel_enable();}
bool rtal_touch_start(){return frame&&xTaskCreatePinnedToCore(task,"jovi_touch",8192,nullptr,3,nullptr,0)==pdPASS;}
void rtal_touch_stats(){Serial.printf("UI SEQ TAPS=%lu\n",(unsigned long)seqTaps.load());Serial.printf("UI MIX FADERS=%lu STEPS=%lu REPEATS=%lu SWITCHES=%lu\n",(unsigned long)mixFaders.load(),(unsigned long)mixSteps.load(),(unsigned long)mixRepeats.load(),(unsigned long)mixSwitches.load());Serial.printf("UI LCD=%u GT911=%u ADDR=0x%02X BUFFER=%u EVENTS=%lu RETRIES=%lu READ_ERR=%lu TIMEOUT=%lu UPDATES=%lu RENDER_MAX=%lu FLUSH_MAX=%lu COMPARE=%u UNCHANGED=%lu\n",lcdOK,touchOK,addr,display.ready()?fmui::BufferedDisplay::Bytes:0,(unsigned long)events.load(),(unsigned long)retries.load(),(unsigned long)readErrors.load(),(unsigned long)touchTimeout.load(),(unsigned long)updates.load(),(unsigned long)renderMax.load(),(unsigned long)flushMax.load(),(unsigned)compareEnabled,(unsigned long)unchanged.load());
Serial.println("UI COLOR MODE=0 RGB565 FIXED");
Serial.printf("UI EDIT TAPS=%lu REPEATS=%lu DRAGS=%lu TICKS=%lu POLL_MAX_MS=%lu FULL_PAINT=%lu PARTIAL_PAINT=%lu\n",(unsigned long)knobTaps.load(),(unsigned long)knobRepeats.load(),(unsigned long)knobDrags.load(),(unsigned long)knobTicks.load(),(unsigned long)pollMax.load(),(unsigned long)fullPaints.load(),(unsigned long)partialPaints.load());
Serial.printf("UI INPUT SEPARATE=%u QUEUE_DROP=%lu RESYNC=%lu DISPATCH_MAX_MS=%lu PAINT_SLICE_MAX_US=%lu PAINT_SLICES=%lu POLL_STACK_FREE=%lu BUTTON_STEPS=%u\n",(unsigned)pollSeparate.load(),(unsigned long)touchQueue.drops(),(unsigned long)inputResync.load(),(unsigned long)dispatchMax.load(),(unsigned long)paintSliceMax.load(),(unsigned long)paintSlices.load(),(unsigned long)pollStackFree.load(),editStep.load());
Serial.printf("UI STEP ACTIVE=%u SAVED=%u NVS=%u STATUS=%s IDLE=%u UNIT=VALUE\n",editStep.load(),savedStep.load(),(unsigned)stepStorageReady.load(),stepStatus(),(unsigned)stepSaveIdle.load());}


// Boot-only restore, before starting GUI. Arduino loop is the sole NVS writer.
void rtal_touch_step_init(unsigned value,bool available){
    stepStorageReady.store(available);
    savedStep.store(available&&rtal_step_valid(value)?value:0);
    editStep.store(savedStep.load()?savedStep.load():RTAL_KNOB_BUTTON_STEPS);
    stepSaveError.store(false);
}
unsigned rtal_touch_step(){return editStep.load();}
unsigned rtal_touch_step_saved(){return savedStep.load();}
bool rtal_touch_step_idle(){return stepSaveIdle.load();}
void rtal_touch_step_result(unsigned value,bool ok){
    if(ok)savedStep.store(value);
    stepSaveError.store(!ok);
}
