/* SPDX-License-Identifier: GPL-3.0-only */
#include "orrery_port.h"
#include "../BoardConfig.h"
#include "orrery_bridge.h"
#define HB_PART orrery_module
#undef HB_DESC
#define HB_DESC const hb_module_t HB_PART __attribute__((used))
#define RTAL_PANEL_SNAPSHOT_ONLY 1
#include "orrery/module/orrery_impl.h"
int rtal_memory_prepare(void) { return ext_prepare(); }
uint32_t rtal_memory_bytes(void) { return (uint32_t)(sizeof(rtal_ext_state_t) + sizeof(md_fx_reverb_t)); }
uint32_t rtal_memory_internal_bytes(void) { return rtal_reverb_is_internal ? (uint32_t)sizeof(md_fx_reverb_t) : 0u; }
uint32_t rtal_memory_psram_bytes(void) { return rtal_memory_bytes() - rtal_memory_internal_bytes(); }
int rtal_memory_ready(void) { return rtal_ext != NULL && rtal_reverb != NULL; }
unsigned rtal_setup_count(void) { return N_SETUPS; }
/* RR02 retains its original internal id 15 for BLANK. */
static unsigned public_setup(unsigned n){return n<15?n:n==15?31:n-1;}
static unsigned internal_setup(unsigned n){return n<15?n:n==31?15:n+1;}
unsigned rtal_current_setup(void) { return public_setup(set.setup); }
const char *rtal_setup_name(unsigned n) { return n < N_SETUPS ? SETUPS[internal_setup(n)].name : "?"; }
void rtal_load(unsigned n) { if(n<N_SETUPS) setup_to(internal_setup(n)); }
static unsigned play_requested;
void rtal_play(void) { play_requested=1; if(!running && !restart) play_toggle(); }
/* Test a fully populated section, not the quiet automatic INTRO.
 * Bench setup is temporary and restored by the host. Original P00–P14 unchanged. */
void rtal_benchmark_play(unsigned mode) {
    if(set.setup>=16 && BACKING) {
        ARR_MORE &= 0x7fu;
        section_ask(mode==2?SEC_LIFT:SEC_MAIN);
        arrange();
    }
    rtal_play();
}
void rtal_stop(void) { play_requested=0; restart=0; band(0); }
void rtal_panic(void) { play_requested=0; rtal_midi_clear(); notes_off(); release(); }
void rtal_live_release(void) { notes_off(); }
void rtal_diag(rtal_engine_diag_t *d) {
    md_session_snapshot_t x = {0};
    (void)md_session_snapshot(&S,&x);
    *d = (rtal_engine_diag_t){ S.ring.rejected,S.ring.release_refused,x.command_errors,x.event_errors,x.parallel_blocks,x.parallel_inline,x.parallel_fallbacks,x.parallel_failed,x.seq_faults,x.seq_dropped,x.seq_base_errors,x.rejected_notes,x.backend_errors,x.owned_notes,x.running,todo | (md_session_pending(&S)<<28) | (restart?0x80000000u:0u), x.meters.clipped, x.meters.clamped, x.last_error };
}

static unsigned resource_auto=1;
void rtal_resource_mode(unsigned enabled){resource_auto=!!enabled;}
void rtal_render(int32_t *out,uint32_t frames){
    S.router.managed_enabled=resource_auto;
    S.router.managed_track=T_LEAD;
    S.router.managed_reserve=resource_auto && (play_requested || running || restart || snap.running) && ((AMBIENT && set.phrase) || SONG_ON);
    orrery_module.render(out,frames);
}
void rtal_resource(rtal_resource_t *r){
    *r=(rtal_resource_t){.enabled=resource_auto,.reserve=S.router.managed_reserve,.denied=S.router.managed_denied,.reclaimed=S.router.managed_reclaimed,.mask=S.par_now};
    for(unsigned t=0;t<MD_TRACKS;t++){
        if(S.instrument[t])r->cap[t]=S.instrument[t]->desc->max_polyphony;
        r->cost[t]=S.track_cost[t];
    }
    for(unsigned i=0;i<MD_MAX_OWNED_NOTES;i++){
        if(S.router.voices[i].used)r->voices[S.router.voices[i].track]++;
        if(S.router.notes[i].used)r->owned[S.router.notes[i].track]++;
    }
}

/* V0.3A: renderer-independent panel capture. Called only on audio owner.
 * draw() continues its original scheduling at block rate; drawing callbacks
 * are no-ops outside this explicit snapshot. No LCD calls on audio core. */
#include "rtal_panel.h"
#include <string.h>
static rtal_panel_frame_t *panel_target;
static uint8_t panel_leds[41];
static const uint8_t midi_tracks[5]={T_LEAD,T_BASS,T_STRINGS,T_DRUMS,T_FX};
static const uint8_t level_map[4]={1,2,0,3};
static unsigned mix_level(unsigned p){return p==4?set.lvl_fx:set.lvl[level_map[p]];}
static uint8_t peak_percent(int32_t v){return v>=32767?100:v<=0?0:(uint8_t)((v*100+16383)/32767);}
static void capture_mix(rtal_panel_frame_t *f){
    f->mix_mute=f->mix_solo=0;
    for(unsigned p=0;p<5;p++){
        unsigned t=midi_tracks[p];f->mix_level[p]=(uint8_t)mix_level(p);
        f->mix_peak[p]=peak_percent(S.mixer.meters.track_peak[t]);
        if(S.mute_mask&(1u<<t))f->mix_mute|=1u<<p;
        if(S.solo_mask&(1u<<t))f->mix_solo|=1u<<p;
        S.mixer.meters.track_peak[t]=0;
    }
    f->mix_peak[5]=peak_percent(S.mixer.meters.master_peak);S.mixer.meters.master_peak=0;
    /* Only peak windows reset: clipping and clamping counters stay cumulative. */
}
static rtal_panel_op_t *panel_op(void){
    if(!panel_target)return 0;
    if(panel_target->count>=RTAL_PANEL_OPS){panel_target->overflow++;return 0;}
    rtal_panel_op_t *o=&panel_target->op[panel_target->count++];memset(o,0,sizeof *o);return o;
}
void rtal_panel_fill(int32_t x,int32_t y,int32_t w,int32_t h,uint16_t c){
    rtal_panel_op_t*o=panel_op();if(o){o->x=x;o->y=y;o->w=w;o->h=h;o->color=c;}
}
void rtal_panel_text(int32_t x,int32_t y,int32_t w,uint32_t big,const char*s,uint16_t c,uint32_t center){
    rtal_panel_op_t*o=panel_op();if(o){o->x=x;o->y=y;o->w=w;o->color=c;o->text=1;o->center=center;o->big=big;strncpy(o->s,s,sizeof o->s-1);}
}
void rtal_panel_led(uint32_t id,uint32_t on){if(id<sizeof panel_leds)panel_leds[id]=on;}
/* Sequencer UI reads the original state and uses the original editing paths.
 * No additional patterns, clock, DSP buffers or persistent format. */
static void capture_sequence(rtal_seq_view_t *v){
    memset(v,0,sizeof *v);v->playing=255;
    switch(set.page){
    case PG_CHORDS:
        v->mode=SEQ_CHORD;v->count=ARP_CHAIN;v->cursor=set.cursor;
        if(running)v->playing=(uint8_t)playing_chord();
        v->bars=BACKING?chord_bars():0;
        for(unsigned i=0;i<ARP_CHAIN;i++){const chord_t*c=&set.chord[i];if(c->kind==CH_NONE)put_s(v->label[i],"-");else {char*p=put_s(v->label[i],NOTE_NAME[c->root%12]);p=put_s(p," ");put_s(p,KIND_NAME[c->kind%N_KINDS]);}}
        break;
    case PG_STEPS:{
        unsigned len=BACKING?PAT_LEN(LCUR):MD_BAND_SEQ_STEPS;
        v->mode=BACKING?SEQ_BASS:SEQ_LEAD;v->count=len;v->cursor=sq_step%len;v->pattern=sq_cur%4;
        v->playing=BACKING?line_playing():seq_playing(0);
        const uint8_t*q=BACKING?PAT(LCUR):sq.step[sq_cur%4];
        unsigned c=BACKING?line_chord():0;
        for(unsigned i=0;i<len;i++){
            unsigned raw=q[i];char*p=v->label[i];
            if(BACKING){if(!(raw&MD_BAND_ROLE_MASK))put_s(p,"REST");else {int n=c<MD_BAND_BACKING_CHORDS?md_band_bass_key(set.chord[c].root,set.chord[c].kind,raw):-1;p=n<0?put_s(p,"?"):put_key(p,(unsigned)n);if(raw&MD_BAND_ROLE_TIE)p=put_s(p,"=");if(raw&MD_BAND_ROLE_ACCENT)put_s(p,"!");}}
            else if(!(raw&127u))put_s(p,"REST");else {p=put_key(p,raw&127u);if(raw&MD_BAND_SEQ_TIE)put_s(p,"=");}
        }break;}
    case PG_SONG:
        if(BACKING){sec_t e=sec_of(sec_cur);v->mode=SEQ_ORDER;v->count=ORDER_SLOTS;v->cursor=ord_cur;v->section=sec_cur;v->on=!!ORDER_ON;v->flags=(uint8_t)((~e.off&15u)|(e.bass_b?16:0)|(e.hold?32:0)|(e.extras&X_TAMBOURINE?64:0));
            uint32_t slot=ORDER_SLOTS;if(running&&ORDER_ON&&!order_hold)(void)order_at_bar(snap.position.quarter/4u,&slot);v->playing=slot;
            for(unsigned i=0;i<ORDER_SLOTS;i++){uint8_t o=*order_at(i);if(o&128u){v->label[i][0]=SECTION_NAME[o&3u][0];char*p=put_s(v->label[i]+1," x");put_u(p,((o>>2)&15u)+1u);}else put_s(v->label[i],"END");}
        }else{v->mode=SEQ_SONG;v->count=MD_BAND_SONG_SLOTS;v->cursor=sq_slot;v->on=!!sq.on;uint32_t slot;seq_playing(&slot);v->playing=slot;for(unsigned i=0;i<v->count;i++){if(sq.song[i]&&sq.song[i]<=4){v->label[i][0]='A'+sq.song[i]-1;v->label[i][1]=0;}else put_s(v->label[i],"END");}}
        break;
    case PG_FXSEQ:
        if(fx_triplets())break;
        v->mode=SEQ_FX;v->count=MD_BAND_FX_EVENTS;v->cursor=fx_cur;
        for(unsigned i=0;i<v->count;i++)put_s(v->label[i],FX_SOUND_NAME[set.fx[i].sound%N_FX_SOUNDS]);
        break;
    }
}
static int sequence_action(unsigned a){
    if(set.page==PG_CHORDS){if(a<ARP_CHAIN){set.cursor=a;touch();return 1;}if(BACKING&&(a==SEQ_BARS||a==SEQ_BARS+1)){algo(a==SEQ_BARS?-1:1);return 1;}}
    else if(set.page==PG_STEPS){unsigned len=BACKING?PAT_LEN(LCUR):MD_BAND_SEQ_STEPS;
        if(a<len){sq_step=a;touch();return 1;}
        if(a>=SEQ_PATTERN&&a<SEQ_PATTERN+4){sq_cur=a-SEQ_PATTERN;if(BACKING)sq_step%=PAT_LEN(LCUR);touch();return 1;}
        if(a==SEQ_REST){if(BACKING)line_write(0);else seq_write(0);return 1;}}
    else if(set.page==PG_SONG){
        if(BACKING){if(a<ORDER_SLOTS){ord_cur=a;touch();return 1;}if(a>=SEQ_SECTION&&a<SEQ_SECTION+4){sec_cur=a-SEQ_SECTION;touch();return 1;}
            if(a>=SEQ_LAYER&&a<SEQ_LAYER+7){for(unsigned k=0;k<27;k++)if(WHITE[k]==(int)(a-SEQ_LAYER)){sections_key(k);return 1;}return 0;}
            if(a==SEQ_TOGGLE){order_switch(!ORDER_ON);return 1;}}
        else{if(a<MD_BAND_SONG_SLOTS){sq_slot=a;touch();return 1;}if(a>=SEQ_ASSIGN&&a<SEQ_ASSIGN+5){sq.song[sq_slot]=a-SEQ_ASSIGN;todo|=G_BANK;touch();return 1;}if(a==SEQ_TOGGLE){song_switch(!sq.on);todo|=G_BANK;touch();return 1;}}}
    else if(set.page==PG_FXSEQ&&!fx_triplets()){
        if(a<MD_BAND_FX_EVENTS){fx_cur=a;return 1;}
        if(a==SEQ_AUDITION){fx_audition();return 1;}
        if(a==SEQ_FX_OFF){set.fx[fx_cur].sound=0;todo|=G_BANK;touch();return 1;}}
    return 0;
}

uint32_t rtal_pc_context(void){
    uint32_t h=keep_hash(&set,&sq);
    const uint8_t *p=(const uint8_t*)&set;
    for(unsigned i=0;i<8;i++)h=(h^p[i])*16777619u;
    const uint32_t ctx[]={sq_cur,sq_step,sq_slot,sec_cur,ord_cur,fx_cur,(uint32_t)sweep_cut,(uint32_t)sweep_res};
    for(unsigned i=0;i<sizeof ctx/sizeof ctx[0];i++)h=(h^ctx[i])*16777619u;
    return h;
}
void rtal_panel_capture(rtal_panel_frame_t*f){
    f->pc_tag=rtal_pc_context();
    f->count=f->overflow=0;f->page=set.page;f->setup=(uint8_t)rtal_current_setup();f->tempo=set.tempo;f->running=running;f->pending=!!(todo||restart||md_session_pending(&S));f->fx_cut=(uint16_t)sweep_cut;f->fx_res=(uint8_t)sweep_res;f->fx_lead=(uint8_t)PH_LEAD;f->fx_box=(uint8_t)PH_BOX;f->oct=set.oct;f->latch=set.latch;f->section=section;f->section_next=section_next;
    strncpy(f->name,SETUP_NAME,sizeof f->name-1);f->name[sizeof f->name-1]=0;memcpy(f->leds,panel_leds,sizeof panel_leds);
    panel_target=f;draw_body(1);panel_target=0;capture_mix(f);capture_sequence(&f->sequence);
}
int rtal_panel_apply(rtal_panel_event_t e){
    switch(e.kind){
    case RTAL_PAGE: if(e.id>=N_PAGES)return 0;page_to(e.id);return 1;
    case RTAL_BUTTON: if(e.id>=18||e.id==HB_BTN_SAVE||e.id==HB_BTN_FX||e.id==HB_BTN_PLAY||e.id==HB_BTN_HOME)return 0;ui(HB_EV_BTN_DOWN|e.id,0);ui(HB_EV_BTN_UP|e.id,0);return 1;
    case RTAL_ENCODER: { unsigned id=e.id&127u; if(id>HB_ENC_PRESETS||e.value< -16||e.value>16||!e.value)return 0; if(e.id&128u){if(id<HB_ENC_KNOB1||id>HB_ENC_KNOB4)return 0;ui(HB_EV_BTN_DOWN|HB_BTN_FX,0);ui(HB_EV_ENC|id,e.value);ui(HB_EV_BTN_UP|HB_BTN_FX,0);}else ui(HB_EV_ENC|id,e.value);return 1; }
    /* Touch INC/DEC requests are already in displayed units, not detents. */
    case RTAL_PARAM_STEP: {
        unsigned id=e.id&127u;
        if(id<HB_ENC_KNOB1||id>HB_ENC_KNOB4||e.value< -16||e.value>16||!e.value)return 0;
        if(e.id&128u)ui(HB_EV_BTN_DOWN|HB_BTN_FX,0);
        knob(id-HB_ENC_KNOB1,e.value,1);
        if(e.id&128u)ui(HB_EV_BTN_UP|HB_BTN_FX,0);
        return 1;
    }
    case RTAL_KEY: if(e.id>=27||e.value<0||e.value>127)return 0;ui((e.value?HB_EV_KEY_DOWN:HB_EV_KEY_UP)|e.id,e.value);return 1;
    case RTAL_PRESET: if(e.id>=N_SETUPS)return 0;rtal_load(e.id);return 1;
    case RTAL_TRANSPORT: if(e.id==1){rtal_play();return 1;}if(e.id==0){rtal_stop();return 1;}return 0;
    case RTAL_SECTION: if(e.id>=N_SECTIONS)return 0;section_ask(e.id);return 1;
    case RTAL_SEQUENCE: return e.value==set.page && sequence_action(e.id);
    case RTAL_MIX:
        if(e.id<5&&e.value>=0&&e.value<=100){rtal_mix_level(e.id,e.value,0);return 1;}
        if(e.id>=8&&e.id<13&&e.value>=-16&&e.value<=16){rtal_mix_level(e.id-8,e.value,1);return 1;}
        if(e.id>=16&&e.id<21){unsigned p=e.id-16;rtal_midi_mute(p,!(muted&(1u<<midi_tracks[p])));return 1;}
        if(e.id>=24&&e.id<29){unsigned p=e.id-24;rtal_mix_solo(p,solo_track!=midi_tracks[p]);return 1;}
        if(e.id==32){for(unsigned p=0;p<5;p++)rtal_midi_mute(p,0);if(solo_track<MD_TRACKS){for(unsigned p=0;p<5;p++)if(midi_tracks[p]==solo_track){rtal_mix_solo(p,0);break;}}return 1;}
        return 0;
    case RTAL_RELEASE: for(unsigned k=0;k<27;k++)key_up(k);return 1;
    default:return 0;
    }
}

/* Physical MIDI uses independent source IDs (24..55), never the original
 * virtual panel/serial note tokens. Tokens are allocated once in PSRAM. */
static md_note_token_t (*external_tokens)[5][128];
static uint8_t external_ch[2][5]; /* channel+1, 0=not used */
int rtal_midi_prepare(void){
    if(external_tokens)return 1;
#if defined(ESP_PLATFORM) || defined(ARDUINO_ARCH_ESP32)
    external_tokens=heap_caps_calloc(2,sizeof *external_tokens,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#else
    external_tokens=calloc(2,sizeof *external_tokens);
#endif
    return external_tokens!=NULL;
}
static md_source_id_t midi_source(unsigned port,unsigned ch){return (md_source_id_t)(24u+port*16u+ch);}
void rtal_midi_release(unsigned port,unsigned part,unsigned ch){
    if(!external_tokens||port>=2||part>=5||ch>=16)return;
    if(external_ch[port][part]!=ch+1)return;
    md_command_t c={.kind=MD_CMD_EVENT};c.event=(md_event_t){.kind=MD_EVENT_SOURCE_RELEASE,.track=MD_ALL_TRACKS,.source=midi_source(port,ch)};
    (void)md_session_submit(&S,&c);memset(external_tokens[port][part],0,sizeof external_tokens[port][part]);external_ch[port][part]=0;
}
void rtal_midi_clear(void){if(!external_tokens)return;for(unsigned p=0;p<2;p++)for(unsigned t=0;t<5;t++)if(external_ch[p][t])rtal_midi_release(p,t,external_ch[p][t]-1);}
int rtal_midi_note(unsigned port,unsigned part,unsigned ch,unsigned key,unsigned vel){
    if(!external_tokens||port>=2||part>=5||ch>=16||key>=128||vel>=128)return 0;
    unsigned track=midi_tracks[part];md_source_id_t source=midi_source(port,ch);
    if(external_ch[port][part]&&external_ch[port][part]!=ch+1)rtal_midi_release(port,part,external_ch[port][part]-1);
    external_ch[port][part]=ch+1;
    if(part==3){if(!vel||key<36||key>=36+MP_VOICES)return 1;md_command_t c={.kind=MD_CMD_EVENT};c.event=(md_event_t){.kind=MD_EVENT_HIT,.track=T_DRUMS,.source=source};c.event.data.hit.voice=key-36;c.event.data.hit.velocity=vel;return !md_session_submit(&S,&c);}
    md_note_token_t *slot=&external_tokens[port][part][key];
    if(*slot){(void)md_session_note_off(&S,track,source,*slot);*slot=0;}
    if(!vel)return 1;
    return !md_session_note_on(&S,track,source,key,vel,0,slot);
}
void rtal_mix_level(unsigned part,int value,int relative){
    if(part>=5)return;int v=(relative?(int)mix_level(part):0)+value;
    v=v<0?0:v>100?100:v;if((unsigned)v==mix_level(part)&&relative)return;
    if(part==4)set.lvl_fx=v;else set.lvl[level_map[part]]=v;todo|=G_MIX;touch();
}
void rtal_midi_level(unsigned part,unsigned value){if(value<=127)rtal_mix_level(part,(value*100+63)/127,0);}
void rtal_mix_solo(unsigned part,unsigned on){
    if(part>=5)return;unsigned t=midi_tracks[part];
    if(solo_track==t){if(!on&&!command(MD_CMD_SOLO,t,0,0)){solo_track=0xff;touch();}return;}
    if(!on)return;
    if(solo_track<MD_TRACKS){if(command(MD_CMD_SOLO,solo_track,0,0))return;solo_track=0xff;}
    if(!command(MD_CMD_SOLO,t,0,1)){solo_track=t;touch();}
}
void rtal_mix_flags(unsigned *m,unsigned *s){*m=*s=0;for(unsigned p=0;p<5;p++){if(muted&(1u<<midi_tracks[p]))*m|=1u<<p;if(solo_track==midi_tracks[p])*s|=1u<<p;}}
void rtal_mix_macro(unsigned macro,unsigned value){if(macro>=4||value>127)return;int v=(value*100+63)/127;macro_to(macro,macro==1?v:v-50);touch();}
void rtal_midi_cc(unsigned port,unsigned part,unsigned ch,unsigned cc,unsigned val){
    if(port>=2||part>=5||ch>=16||val>=128)return;
    if(cc==120||cc==123){rtal_midi_release(port,part,ch);return;}
    if(cc==7){rtal_midi_level(part,val);return;}
    if(cc==74&&(part==0||part==1)){int v=(int)(val*100u/127u)-50;if(part==0){set.lead_cut=v;todo|=G_LEAD;}else{set.bass_cut=v;todo|=G_BASS;}touch();return;}
    if(cc==1&&part==0){sweep_cut=990-(int32_t)val*6;sweep_send();touch();return;}
    if(cc==64&&part!=3){if(external_ch[port][part]&&external_ch[port][part]!=ch+1)rtal_midi_release(port,part,external_ch[port][part]-1);external_ch[port][part]=ch+1;md_command_t c={.kind=MD_CMD_SUSTAIN,.track=midi_tracks[part],.value=val>=64};c.event.source=midi_source(port,ch);(void)md_session_submit(&S,&c);}
}
void rtal_midi_bend(unsigned port,unsigned part,unsigned ch,unsigned value){if(port>=2||part>=5||ch>=16||value>=16384)return;unsigned t=midi_tracks[part];if(!S.instrument[t]||!(S.instrument[t]->desc->capabilities&MD_CAP_BEND))return;md_command_t c={.kind=MD_CMD_EVENT};c.event=(md_event_t){.kind=MD_EVENT_BEND,.track=t,.source=midi_source(port,ch)};c.event.data.value=((int32_t)value-8192)*16;(void)md_session_submit(&S,&c);}
void rtal_midi_tempo(unsigned bpm){if(bpm>=40&&bpm<=240&&set.tempo!=bpm){set.tempo=bpm;todo|=G_TEMPO;}}
void rtal_midi_continue(void){if(!running&&!restart){if(!command(MD_CMD_CONTINUE,0,0,0)){running=1;play_requested=1;}}}
void rtal_midi_position(uint32_t *q,unsigned *u,unsigned *run){*q=S.clock.position.quarter;*u=S.clock.position.unit;*run=S.clock.running;}
int rtal_midi_quiet(void){return !running&&!restart&&!todo&&!md_session_pending(&S)&&md_router_owned_count(&S.router)==0;}
void rtal_midi_section(unsigned s){if(s<N_SECTIONS)section_ask(s);}
void rtal_midi_mute(unsigned part,unsigned on){if(part>=5)return;unsigned t=midi_tracks[part];on=!!on;if(((muted>>t)&1u)==on)return;if(!command(MD_CMD_MUTE,t,0,on)){muted=(uint8_t)(on?muted|(1u<<t):muted&~(1u<<t));touch();}}

/* Library payload uses original RR02 record, no transient DSP state. */
#include "rtal_library.h"
_Static_assert(sizeof(record)==JOVI_RECORD_BYTES,"RR02 record layout");
void rtal_record_export(uint8_t *out){record.set=set;record.set.magic=SET_MAGIC;record.set.latch=0;record.sq=sq;memcpy(out,&record,sizeof record);}
int rtal_pc_record_valid(const uint8_t *in){
    set_t a;memcpy(&a,in,sizeof a);
    return a.magic==SET_MAGIC&&a.setup<N_SETUPS&&a.scene<MD_BAND_SCENES;
}
int rtal_record_import(const uint8_t *in){
    set_t a;seq_t q;memcpy(&a,in,sizeof a);memcpy(&q,in+sizeof a,sizeof q);
    if(a.magic!=SET_MAGIC||a.setup>=N_SETUPS||a.scene>=MD_BAND_SCENES)return 0;
    uint8_t page=set.page,oct=set.oct;
    rtal_stop();rtal_panic();scene_preview=1;
    set=a;sq=q;sanitize();seq_sanitize(&sq,set.setup);set.page=page;set.oct=oct;setup_refresh();return 1;
}
void rtal_factory_recall(unsigned n){
    if(n>=N_SETUPS)return;
    uint8_t page=set.page,oct=set.oct;rtal_stop();rtal_panic();
    unsigned i=internal_setup(n);factory(i);memset(&sq,0,sizeof sq);sanitize();seq_sanitize(&sq,i);set.page=page;set.oct=oct;scene_preview=1;setup_refresh();
}

void rtal_library_restart(void){play_requested=1;restart=1;}

unsigned rtal_library_running(void){return running||restart||snap.running;}
