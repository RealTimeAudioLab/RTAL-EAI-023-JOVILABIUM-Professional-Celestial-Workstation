/* SPDX-License-Identifier: GPL-3.0-only */
#include "../../src/rtal_touch.cpp"
#include <cassert>
// Host calls are deliberately stubbed. Test actual presentation and hit dispatch.
static char libraryCommand[96];
extern "C" int rtal_host_library_send(const char*s){snprintf(libraryCommand,sizeof libraryCommand,"%s",s);return 1;}
static rtal_panel_event_t last;static unsigned sent;
static uint32_t mockMidiConfig=JOVI_MIDI_DEFAULT;static unsigned mockMidiArm=0;
extern "C" uint32_t rtal_host_midi_config(){return mockMidiConfig;}
extern "C" unsigned rtal_host_midi_armed(){return mockMidiArm;}
extern "C" unsigned rtal_host_learn_get(unsigned){return JOVI_LEARN_EMPTY;}
extern "C" int rtal_host_panel_enable(){return 1;}
extern "C" int rtal_host_panel_read(rtal_panel_frame_t*){return 0;}
extern "C" int rtal_host_panel_send(rtal_panel_event_t e){last=e;sent++;return 1;}
extern "C" const char*rtal_setup_name(unsigned n){static const char* names[]={"DRIFT","PULSE","AIRGLOW","MAGNET","LASER","HIGH CLOUDS","OPEN WATER","EVENING HORIZON","NIGHT TRANSIT","BLUE ATMOSPHERE","NEON","DAWN","TEMPLE","ICE","WIDE SKY","CELESTIAL DAWN","ORBITAL MOTION","SILENT PLANET","CRYSTAL RAIN","NEBULA DREAMS","GRAVITY WAVES","LUNAR ECHOES","SOLAR WINDS","DEEP SPACE","COSMIC GARDEN","ELECTRIC HORIZON","DISTANT SIGNALS","SATURN RINGS","INTERSTELLAR","AURORA BOREALIS","ETERNAL ORBIT","BLANK"};return names[n%32];}
int main(int argc,char**argv){assert(argc==3);FILE *f=fopen(argv[1],"rb");assert(f);static rtal_panel_frame_t fr,play,drift;frame=&fr;assert(display.begin());unsigned frames=0,edits=0,sliceChecks=0,seqchecks=0;rtal_touch_step_init(0,true);assert(rtal_touch_step()==RTAL_KNOB_BUTTON_STEPS);
    for(unsigned c=0;c<65536;c++){assert(display.blend565(c,0xffff,0)==c);assert(display.blend565(c,0,3)==0);assert(display.blend565(c,c,1)==c);assert(display.blend565(c,c,2)==c);}puts("RGB565 BLEND PASS 262144 endpoint/identity checks");
    while(fread(frame,sizeof *frame,1,f)==1){
        frame->seq=1;view=0;shift=false;held=false;awaitPage=-1;
        if(frame->setup==6||frame->setup==0){rtal_touch_step_init(1,true);char path[256];snprintf(path,sizeof path,frame->setup==6?"%s/page%02u.tsv":"%s/drift%02u.tsv",argv[2],frame->page);trace=fopen(path,"w");assert(trace);}
        if(frame->setup==6&&frame->page==11)play=*frame;
        if(frame->setup==0&&frame->page==11)drift=*frame;
        draw(PAINT_ALL);if(sequencerView()){rtal_seq_cell_t cells[24];unsigned n=rtal_seq_cells(&frame->sequence,cells);assert(n<=24);for(unsigned i=0;i<n;i++){auto c=cells[i];unsigned before=sent;touchDown(c.x+c.w/2,c.y+c.h/2);if(c.action==255)assert(sent==before);else{assert(sent==before+1&&last.kind==RTAL_SEQUENCE&&last.id==c.action&&last.value==((frame->setup<<4)|frame->page));seqchecks++;}endTouch();}}if(trace){fclose(trace);trace=nullptr;}
        for(unsigned i=0;i<4;i++){
            unsigned value=rtal_step_options[i];view=3;unsigned old=sent;
            touchDown(4+i*119+50,165);assert(sent==old&&rtal_touch_step()==value);endTouch();view=0;
            for(unsigned fx=0;fx<2;fx++){shift=fx;
                if(frame->page==5&&!shift)continue;for(unsigned k=0;k<4;k++){auto card=rtal_knob_read(frame,k,shift);if(!card.enabled)continue;for(int dir=-1;dir<=1;dir+=2){unsigned old=sent;touchDown(k*120+(dir<0?30:90),rtal_celestial_button_y(frame->page)+5);assert(sent==old+1&&last.kind==RTAL_PARAM_STEP&&last.id==((HB_ENC_KNOB1+k)|(shift?128:0))&&last.value==dir*(int)value);endTouch();edits++;}}
            }shift=false;
        }
        // Exercise actual incremental paint planner and draw routines on every page.
        for(unsigned v=0;v<5;v++){view=v;unsigned flags=PAINT_ALL;unsigned n=0;while(flags){unsigned part=choosePaint(flags);assert(part&&(part&flags)==part);draw(part);flags&=~part;assert(++n<=8);}sliceChecks++;}
        view=0;frames++;
    }
    fclose(f);assert(frames==384);assert(rect_clipped==0);char path[256];snprintf(path,sizeof path,"%s/splash.tsv",argv[2]);trace=fopen(path,"w");assert(trace);drawSplash();fclose(trace);trace=nullptr;
    *frame=play;view=2;snprintf(path,sizeof path,"%s/library.tsv",argv[2]);trace=fopen(path,"w");assert(trace);draw(PAINT_ALL);fclose(trace);trace=nullptr;
    for(unsigned v : {1u,3u,4u}){view=v;snprintf(path,sizeof path,"%s/view%u.tsv",argv[2],v);trace=fopen(path,"w");assert(trace);draw(PAINT_ALL);fclose(trace);trace=nullptr;}
    view=0;*frame=play;
    for(unsigned i=0;i<32;i++){frame->setup=i;snprintf(frame->name,sizeof frame->name,"%s",rtal_setup_name(i));for(unsigned state=0;state<3;state++){frame->running=state==1;frame->bench=state==2;draw(PAINT_HEADER);}}
    frame->setup=159;strcpy(frame->name,"WWWWWWWWWWWWWWWWWWWWWWW");frame->pending=1;draw(PAINT_HEADER);
    char first[40],second[40],worst[40];unsigned nameChecks=0;for(unsigned c=32;c<=126;c++){snprintf(worst,sizeof worst,"U127 %023d *",0);for(unsigned i=5;i<28;i++)worst[i]=c;assert(jovi_text_width(worst,5)<=NAME_W||wrapProgramName(worst,5,first,second)||wrapProgramName(worst,1,first,second));drawProgramName(worst);nameChecks++;}printf("HEADER PASS 96 factory/status combinations, %u max-length character cases\n",nameChecks);
    *frame=drift;rtal_touch_step_init(1,true);frame->running=1;snprintf(path,sizeof path,"%s/header_play.tsv",argv[2]);trace=fopen(path,"w");assert(trace);draw(PAINT_ALL);fclose(trace);trace=nullptr;
    *frame=play;frame->setup=159;strcpy(frame->name,"MY EVENING ATMOSPHERE");frame->bench=1;snprintf(path,sizeof path,"%s/header_long.tsv",argv[2]);trace=fopen(path,"w");assert(trace);draw(PAINT_ALL);fclose(trace);trace=nullptr;
    *frame=play;
    // Timestamped raw reports: tap, repeat, release and fine drag are
    // dispatched by the same consumer used in the firmware, not a second model.
    view=0;shift=false;awaitPage=-1;endTouch();*frame=play;
    auto sample=[&](uint32_t t,int st,int x,int y){mockMillis=t;assert(touchQueue.push({t,(int16_t)x,(int16_t)y,(int8_t)st}));serviceInput(t);};
    int by=rtal_celestial_button_y(frame->page)+5;unsigned before=sent;
    for(unsigned i=0;i<4;i++){
        unsigned value=rtal_step_options[i];uint32_t t=1000+i*2000;
        // Actual SYSTEM button selection, then +/- and hold/repeat/release.
        view=3;sample(t,1,4+i*119+50,165);sample(t+12,0,4+i*119+50,165);assert(rtal_touch_step()==value);view=0;
        before=sent;sample(t+100,1,90,by);assert(sent==before+1&&last.kind==RTAL_PARAM_STEP&&last.value==(int)value);
        sample(t+500,1,90,by);assert(sent==before+2&&last.kind==RTAL_PARAM_STEP&&last.value==(int)value);
        sample(t+512,0,90,by);mockMillis=t+800;serviceInput(mockMillis);assert(sent==before+2&&!held);
        sample(t+900,1,30,95);before=sent;sample(t+912,1,35,95);assert(sent==before+1&&last.kind==RTAL_ENCODER&&last.value==1);
        sample(t+924,0,35,95);assert(!held);
    }
    // Restore, invalid stored value fallback, errors and successful save.
    rtal_touch_step_init(2,true);assert(rtal_touch_step()==2&&!strcmp(stepStatus(),"SAVED"));
    rtal_touch_step_init(255,true);assert(rtal_touch_step()==RTAL_KNOB_BUTTON_STEPS&&!strcmp(stepStatus(),"DEFAULT"));
    rtal_touch_step_init(10,false);assert(rtal_touch_step()==RTAL_KNOB_BUTTON_STEPS&&!strcmp(stepStatus(),"RAM ONLY"));
    rtal_touch_step_init(1,true);view=3;touchDown(4+3*119+50,165);endTouch();assert(!strcmp(stepStatus(),"PENDING"));
    rtal_touch_step_result(10,false);assert(!strcmp(stepStatus(),"SAVE ERROR"));
    rtal_touch_step_result(10,true);assert(!strcmp(stepStatus(),"SAVED"));
    // Existing system actions still dispatch correctly in new positions.
    before=sent;touchDown(50,200);assert(sent==before+1&&last.kind==RTAL_VOLUME);endTouch();
    touchDown(250,200);assert(last.kind==RTAL_RELEASE);endTouch();touchDown(330,200);assert(view==4);endTouch();view=3;touchDown(430,200);assert(view==4);endTouch();draw(PAINT_ALL);touchDown(100,128);assert(last.kind==RTAL_MIDI_CONFIG&&last.id==0&&last.value==2);endTouch();touchDown(300,128);assert(last.kind==RTAL_MIDI_CONFIG&&last.id==1&&last.value==1);endTouch();touchDown(210,170);assert(last.kind==RTAL_MIDI_CONFIG&&last.id==2&&last.value==2);endTouch();touchDown(80,200);assert(last.kind==RTAL_MIDI_CONFIG&&last.id==3);endTouch();touchDown(210,200);assert(last.kind==RTAL_MIDI_CONFIG&&last.id==4);endTouch();touchDown(400,200);assert(last.kind==RTAL_MIDI_CONFIG&&last.id==5);endTouch();
    // Mixer exact coordinate dispatch for all channels, absolute drag and step buttons.
    view=0;shift=false;awaitPage=-1;endTouch();frame->page=5;frame->bench=0;rtal_touch_step_init(1,true);
    for(unsigned c=0;c<6;c++){
        unsigned p=rtal_mix_parts[c];int x=c*80;unsigned old=sent;
        touchDown(x+26,106);assert(sent==old+1&&last.kind==RTAL_MIX&&last.id==p&&last.value==100);endTouch();
        touchDown(x+26,158);assert(last.id==p&&last.value==0);endTouch();
        touchDown(x+15,174);assert(last.kind==RTAL_MIX&&last.id==8+p&&last.value==-1);endTouch();
        touchDown(x+60,174);assert(last.id==8+p&&last.value==1);endTouch();
        touchDown(x+15,201);assert(last.id==(p==5?32:16+p));endTouch();
        touchDown(x+60,201);assert(last.id==(p==5?32:24+p));endTouch();
    }
    sample(9000,1,25,158);assert(mixDrag==2&&last.value==0);sample(9012,1,155,132);assert(last.id==2&&last.value==50);sample(9024,1,155,106);assert(last.id==2&&last.value==100);sample(9036,0,155,106);assert(mixDrag==-1);
    unsigned oldmix=sent;sample(9100,1,60,174);assert(last.id==10&&last.value==1&&sent==oldmix+1);sample(9500,1,60,174);assert(sent==oldmix+2&&last.id==10);sample(9512,0,60,174);assert(mixRepeatPart==-1);
    static rtal_panel_frame_t meterOnly;meterOnly=*frame;meterOnly.mix_peak[0]=(frame->mix_peak[0]+1)%101;assert(changedParts(frame,&meterOnly)==PAINT_METERS);assert(choosePaint(PAINT_METERS)==PAINT_METERS);draw(PAINT_METERS);
    frame->mix_peak[0]=100;frame->mix_peak[1]=80;frame->mix_level[2]=63;frame->mix_mute=1;frame->mix_solo=4;draw(PAINT_ALL);
    touchDown(330,258);assert(shift&&!mixerView());endTouch();touchDown(330,258);assert(!shift&&mixerView());endTouch();*frame=play;
    puts("MIX UI PASS six strip absolute/relative controls, mute/solo/all, locked-part drag, FX SHIFT access");
    // Shared footer geometry and exact action mapping, including bench STOP.
    unsigned footerchecks=0;
    for(int i=0;i<16;i++){
        int x=(i%8)*60+30,y=i<8?232:258;assert(footerHit(x,y)==i);
        assert(jovi_text_width(footerNames[i],1)<=53);
        view=0;shift=false;frame->bench=0;unsigned old=sent;touchDown(x,y);
        if(i==FT_START||i==FT_STOP)assert(sent==old+1&&last.kind==RTAL_TRANSPORT&&last.id==(i==FT_START));
        else if(i>=FT_PREV&&i<=FT_ALGO_PLUS){int r=i-FT_PREV+1;assert(sent==old+1&&last.kind==RTAL_ENCODER&&last.id==(r<=2?HB_ENC_PRESETS:r<=4?HB_ENC_SELECT:HB_ENC_ALGORITHM)&&last.value==((r&1)?-1:1));}
        else if(i>=FT_REC&&i<=FT_OCT_PLUS){const unsigned ids[]={HB_BTN_REC,HB_BTN_SEL,HB_BTN_ARP,HB_BTN_OCT_DOWN,HB_BTN_OCT_UP};assert(sent==old+1&&last.kind==RTAL_BUTTON&&last.id==ids[i-FT_REC]);}
        else if(i==FT_FX)assert(shift&&sent==old);
        else if(i==FT_KEYS)assert(view==1&&sent==old);
        else if(i==FT_LIB)assert(view==2&&sent==old);
        endTouch();footerchecks++;
    }
    frame->bench=1;view=0;shift=false;for(int i=0;i<16;i++){unsigned old=sent;touchDown((i%8)*60+30,i<8?232:258);assert(sent==old+(i==FT_STOP));endTouch();footerchecks++;}frame->bench=0;
    printf("FOOTER PASS %u normal/benchmark dispatch checks; all labels fit\n",footerchecks);
    // Queue overflow must cancel a held virtual note and prevent an accidental
    // retrigger until a fresh release. The producer never overwrites unread data.
    view=1;sample(10000,1,10,120);assert(key==0&&last.kind==RTAL_KEY&&last.value==100);
    for(int i=0;i<64;i++)assert(touchQueue.push({10001u+(unsigned)i,10,120,1}));assert(!touchQueue.push({10100,10,120,1}));
    mockMillis=10100;serviceInput(mockMillis);assert(key==-1&&!held&&resyncContact&&last.kind==RTAL_KEY&&last.value==0);
    before=sent;sample(10112,1,10,120);assert(sent==before);sample(10124,0,10,120);assert(!resyncContact);
    sample(10136,1,10,120);assert(key==0&&sent==before+1);sample(10148,0,10,120);assert(key==-1&&last.value==0);
    // Actual LIB touch handler, real cache metadata, names and confirmation.
    assert(jovi_lib_init());jovi_lib_ready(1);jovi_record rec={};memcpy(rec.data,"RR02",4);strcpy(rec.name,"USER A");rec.present=1;jovi_record_seal(&rec,0,1,1);jovi_lib_boot_record(0,&rec);
    *frame=play;frame->running=0;view=2;libUser=false;libPage=libSlot=libAction=factoryPage=0;endTouch();touchDown(410,88);endTouch();assert(factoryPage==1);draw(PAINT_ALL);touchDown(430,205);assert(last.kind==RTAL_LIBRARY&&last.value==31);endTouch();view=2;touchDown(150,88);assert(libUser);endTouch();draw(PAINT_ALL);
    touchDown(145,172);assert(libAction==1);endTouch();draw(PAINT_ALL);touchDown(320,172);assert(libAction==0);endTouch();
    touchDown(145,172);endTouch();touchDown(430,172);assert(last.kind==RTAL_LIBRARY&&last.id==1&&last.value==0);endTouch();
    touchDown(325,172);assert(libAction==4&&!strcmp(libEdit,"USER A"));endTouch();draw(PAINT_ALL);touchDown(180,204);endTouch();touchDown(20,120);endTouch();assert(!strcmp(libEdit,"A"));touchDown(420,204);endTouch();assert(!strcmp(libraryCommand,"@RENAME 0 A")&&libAction==0);
    touchDown(220,172);assert(libAction==3&&libSource==0);endTouch();touchDown(145,115);assert(libSlot==1);endTouch();draw(PAINT_ALL);touchDown(430,172);assert(!strcmp(libraryCommand,"@COPY 0 1"));endTouch();
    touchDown(145,172);assert(libAction==5);endTouch();draw(PAINT_ALL);touchDown(420,204);endTouch();assert(!strncmp(libraryCommand,"@SAVEAS 1 ",10));
    touchDown(20,115);endTouch();touchDown(430,172);assert(libAction==2);endTouch();draw(PAINT_ALL);touchDown(430,172);assert(last.kind==RTAL_LIBRARY&&last.id==2&&last.value==0);endTouch();
    for(unsigned i=0;i<15;i++){touchDown(430,202);endTouch();}assert(libPage==15&&libSlot==120);touchDown(430,145);endTouch();assert(libSlot==127);draw(PAINT_ALL);
    assert(rect_clipped==0);puts("LIB UI MOCK PASS factory/user switch, overwrite/cancel, rename keyboard, copy, save as, delete confirmation, all 16 pages through U127");
    printf("INPUT MOCK PASS steps 1/2/5/10, repeat/release, fine drag, restore/fallback/status, system actions, overflow resync/key release; %u sliced page/view combinations\n",sliceChecks);
    printf("UI MOCK PASS %u real engine snapshots, %u touch +/- event dispatches, %u text draws in screen bounds; fixed RGB565 and header states PASS\n",frames,edits,text_calls);
    printf("SEQUENCE UI PASS %u direct grid button dispatches on real engine snapshots\n",seqchecks);
    puts("Mock GFX/Wire/FreeRTOS APIs: no device rendering, timing, actual firmware compilation or GT911 claim.");
}
