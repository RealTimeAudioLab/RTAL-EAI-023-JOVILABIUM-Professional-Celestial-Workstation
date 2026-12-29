/* SPDX-License-Identifier: GPL-3.0-only */
/* Compile actual ESP host code with minimal C API stubs; exercise MIDI
 * dispatcher and queue state. Engine calls are separately tested natively. */
#include "../../src/rtal_host.c"
#include <assert.h>
int64_t mock_time;
/* Only used to link other serial command branches in dispatcher tests. */
const hb_module_t orrery_module={0};
static unsigned mock_auto=1;
void rtal_resource(rtal_resource_t*r){memset(r,0,sizeof *r);r->enabled=mock_auto;}
void rtal_resource_mode(unsigned enabled){(void)enabled;}
static unsigned mock_run,mock_par;
void rtal_diag(rtal_engine_diag_t*d){memset(d,0,sizeof *d);d->running=mock_run;d->parallel_blocks=mock_par;}
int rtal_memory_ready(void){return 1;}
uint32_t rtal_memory_internal_bytes(void){return 0;}
uint32_t rtal_memory_psram_bytes(void){return 0;}
unsigned rtal_setup_count(void){return 32;}
void rtal_live_release(void){}

static unsigned note_count, note_part,note_port,note_ch,note_key,note_vel,clear_count,loaded,play_count,stop_count,cont_count,level_part,level_value,section,mutepart,muteval;
static unsigned qpos,upos,playing,bpm,cc_count;
void rtal_midi_clear(void){clear_count++;}
int rtal_midi_note(unsigned port,unsigned part,unsigned ch,unsigned key,unsigned vel){note_count++;note_part=part;note_port=port;note_ch=ch;note_key=key;note_vel=vel;return 1;}
void rtal_midi_cc(unsigned port,unsigned part,unsigned ch,unsigned cc,unsigned val){(void)port;(void)part;(void)ch;(void)cc;(void)val;cc_count++;}
void rtal_midi_bend(unsigned p,unsigned t,unsigned c,unsigned v){(void)p;(void)t;(void)c;(void)v;}
void rtal_midi_level(unsigned p,unsigned v){level_part=p;level_value=v;}
void rtal_midi_tempo(unsigned v){bpm=v;}
void rtal_midi_continue(void){cont_count++;playing=1;}
void rtal_midi_position(uint32_t *q,unsigned *u,unsigned *run){*q=qpos;*u=upos;*run=playing;}
int rtal_midi_quiet(void){return !playing;}
void rtal_midi_section(unsigned s){section=s;}
static unsigned mock_mute, mock_solo, mock_seq_calls;
void rtal_midi_mute(unsigned p,unsigned v){mutepart=p;muteval=v;if(v)mock_mute|=1u<<p;else mock_mute&=~(1u<<p);}
static unsigned solo_part,solo_value,macro_part,macro_value;
void rtal_mix_level(unsigned p,int v,int rel){(void)rel;level_part=p;level_value=v;}
void rtal_mix_flags(unsigned*m,unsigned*s){*m=mock_mute;*s=mock_solo;}
void rtal_mix_solo(unsigned p,unsigned v){solo_part=p;solo_value=v;if(v)mock_solo=1u<<p;else mock_solo&=~(1u<<p);}
void rtal_mix_macro(unsigned p,unsigned v){macro_part=p;macro_value=v;}
void rtal_load(unsigned p){loaded=p;}
void rtal_factory_recall(unsigned p){loaded=p;}
int rtal_record_import(const uint8_t*p){loaded=p[4];return 1;}
static uint32_t mock_context=123;
uint32_t rtal_pc_context(void){return mock_context;}
int rtal_pc_record_valid(const uint8_t*p){return !memcmp(p,"RR02",4);}
void rtal_record_export(uint8_t*p){memset(p,0,240);memcpy(p,"RR02",4);p[4]=loaded;}
void rtal_library_restart(void){playing=1;}
unsigned rtal_library_running(void){return playing;}
unsigned rtal_current_setup(void){return loaded;}
const char*rtal_setup_name(unsigned n){(void)n;return "MOCK";}
void rtal_play(void){play_count++;playing=1;qpos=upos=0;}
void rtal_benchmark_play(unsigned mode){(void)mode;rtal_play();}
void rtal_stop(void){stop_count++;playing=0;}
void rtal_panic(void){rtal_midi_clear();}
int rtal_panel_apply(rtal_panel_event_t e){if(e.kind==RTAL_SEQUENCE){mock_seq_calls++;return e.value==9;}if(e.kind==RTAL_MIX&&e.id==32)mock_mute=mock_solo=0;return 1;}
static void input(unsigned port,unsigned st,unsigned a,unsigned b){assert(rtal_host_midi_rx((jovi_midi_msg){(uint32_t)mock_time,port,st,a,b}));midi_service();}
/* State machine regression: measured audio statistics are supplied as fixtures,
 * not actual ESP timing. Real-engine rendering is tested separately. */
static void drain_reports(void){char line[RTAL_REPORT_SIZE];while(xQueueReceive(reports,line,0)==pdTRUE){}}
static void validation_mock(unsigned plan,unsigned late,unsigned expected,unsigned outside_error){
    const char*cmd=plan==3?"@VALIDATE":plan==2?"@VALIDATE LONG":"@VALIDATE QUICK";
    command(cmd);assert(validation.active&&bench.active&&validation.pre_ok&&atomic_load(&midi_bench_gate));drain_reports();
    for(unsigned n=0;n<128;n++){bench_tick();drain_reports();}
    assert(validation.cache_slots==128&&!validation.cache_bad);
    unsigned n=plan==3?192:96;
    for(unsigned i=0;i<n;i++){
        assert(bench.active&&validation.active&&bench.p==(i%96)/3&&bench.mode==i%3);
        assert(bench.nmeasure==((plan==2||i>=96)?2048:512));
        bench.phase=3;mock_run=bench.mode!=0;rtal_diag(&bench.before);mock_par++;
        memset(&test,0,sizeof test);test.n=bench.nmeasure;test.peak_l=100;test.work_max=late&&i==7?5900:5400;test.late=late&&i==7;
        case_finish(0);drain_reports();
        assert(atomic_load(&midi_bench_gate));
    }
    assert(bench.phase==4&&bench.active&&validation.cases==n);
    mock_run=0;live.write_err+=outside_error;bench.age=SETTLE-1;bench_tick();
    assert(!bench.active&&!validation.active&&!atomic_load(&midi_bench_gate));
    assert(validation.outcome==expected&&validation.restore_ok&&validation.fail==late&&validation.late_blocks==late);
    assert(validation.blocks==(plan==3?96u*(512+2048):96u*(plan==2?2048:512)));
    assert(volume==12&&mock_mute==1&&mock_solo==4&&active_id==6&&loaded==6);drain_reports();
}
int main(void){
    reports=xQueueCreate(12,RTAL_REPORT_SIZE);
    char quiet_line[RTAL_REPORT_SIZE];
    h_log("quiet test");assert(!rtal_host_report(quiet_line));
    dispatch_queued_command("!@HELLO");assert(!rtal_host_report(quiet_line));
    dispatch_queued_command("@HELLO");assert(rtal_host_report(quiet_line));
    while(rtal_host_report(quiet_line)){}
    puts("FINAL SERIAL PASS quiet local commands and engine log; explicit CDC reply retained");
    midi_rx=xQueueCreate(MIDI_RX_CAPACITY,sizeof(jovi_midi_msg));midi_tx=xQueueCreate(32,1);rtal_host_midi_init(JOVI_MIDI_DEFAULT);
    input(0,0x90,60,99);assert(note_count==1&&note_part==0&&note_ch==0&&note_key==60&&note_vel==99);
    input(1,0x92,64,100);assert(note_count==2&&note_port==1&&note_part==2);input(1,0x82,64,23);assert(note_vel==0);
    input(0,0x9f,67,100);assert(note_count==3);input(0,0xc0,6,0);assert(loaded==6);
    input(0,0xc1,4,0);assert(loaded==6);input(0,0xb0,82,127);assert(section==2);input(0,0xb0,88,127);assert(mutepart==2&&muteval==1);
    midi_settings(2,4);midi_settings(3,0);assert(rtal_host_midi_armed());input(1,0xbe,23,71);assert(!rtal_host_midi_armed()&&level_part==4&&level_value==71);input(0,0xbe,23,54);assert(level_value==71);input(1,0xbe,23,30);assert(level_value==30);midi_settings(4,0);assert(jovi_cc(rtal_host_midi_config())==127);
    /* Five independent bindings, including unmapped channels and both ports. */
    for(unsigned p=0;p<5;p++){midi_settings(2,p);midi_settings(3,0);input(p&1,0xbf,40+p,50+p);assert(level_part==p&&level_value==50+p);}
    uint64_t pack=rtal_host_learn_pack();assert(jovi_learn_pack_valid(pack));
    for(unsigned p=0;p<5;p++){input(p&1,0xbf,40+p,80+p);assert(level_part==p&&level_value==80+p);}
    midi_settings(2,1);midi_settings(3,0);input(0,0xbf,40,90);assert(rtal_host_learn_get(0)==JOVI_LEARN_EMPTY&&rtal_host_learn_get(1)==jovi_learn_code(0,15,40));
    assert(!rtal_host_learn_restore(UINT64_MAX));rtal_host_midi_init(JOVI_MIDI_DEFAULT);assert(rtal_host_learn_restore(pack));
    for(unsigned p=0;p<5;p++){input(p&1,0xbf,40+p,20+p);assert(level_part==p&&level_value==20+p);}
    for(unsigned p=0;p<5;p++){midi_settings(2,p);midi_settings(4,0);assert(rtal_host_learn_get(p)==JOVI_LEARN_EMPTY);}
    uint32_t legacy=jovi_learn_mirror(jovi_field(JOVI_MIDI_DEFAULT,6,7,3),jovi_learn_code(1,14,72));rtal_host_midi_init(legacy);assert(rtal_host_learn_get(3)==jovi_learn_code(1,14,72));midi_settings(4,0);
    input(0,0xb0,95,127);assert(solo_part==0&&solo_value==1);input(0,0xb0,99,0);assert(solo_part==4&&solo_value==0);
    for(unsigned k=0;k<4;k++){input(0,0xb0,20+k,67+k);assert(macro_part==k&&macro_value==67+k);}input(0,0xb0,24,64);assert(volume==50);volume=70;
    puts("MULTI LEARN PASS all 5 parts, separate DIN/USB and channel, nonselected targets, duplicate move, pack/restore, legacy migration, clear; solo and macro CC/master");
    midi_settings(0,3);input(0,0x90,60,100);assert(note_count==3);input(0,0x92,60,100);assert(note_count==4&&note_part==0);
    midi_settings(1,JOVI_EXT_DIN);unsigned oldplay=play_count;input(1,0xfa,0,0);assert(play_count==oldplay);input(0,0xfa,0,0);assert(play_count==oldplay+1);
    for(unsigned i=0;i<13;i++){mock_time+=20833;input(0,0xf8,0,0);}assert(bpm==120&&midi_bpm==120);
    input(0,0xfc,0,0);assert(!playing);input(0,0xfb,0,0);assert(cont_count==1&&playing);
    mock_time+=1000001;midi_service();assert(!playing&&midi_lost==1);midi_after_render();assert(!uxQueueMessagesWaiting(midi_tx));
    midi_settings(1,JOVI_INT);rtal_play();midi_after_render();uint8_t st;assert(rtal_host_midi_tx(&st)&&st==0xfa);assert(rtal_host_midi_tx(&st)&&st==0xf8);upos=400;midi_after_render();assert(rtal_host_midi_tx(&st)&&st==0xf8);rtal_stop();midi_after_render();assert(rtal_host_midi_tx(&st)&&st==0xfc);
    unsigned clear=clear_count;for(unsigned i=0;i<MIDI_RX_CAPACITY;i++)assert(rtal_host_midi_rx((jovi_midi_msg){0,0,0x92,60,100}));assert(!rtal_host_midi_rx((jovi_midi_msg){0,0,0x82,60,0}));midi_service();assert(clear_count==clear+1&&!uxQueueMessagesWaiting(midi_rx));
    bench.active=1;unsigned old=note_count;input(0,0x92,60,100);assert(note_count==old);bench.active=0;
    /* Dense irrelevant traffic must never occupy the relevant RX queue. */
    unsigned initial_drops=atomic_load(&midi_drop), initial_filtered=atomic_load(&midi_prefilter[0]);
    for(unsigned i=0;i<10000;i++){assert(rtal_host_midi_rx((jovi_midi_msg){0,0,0xf8,0,0}));assert(rtal_host_midi_rx((jovi_midi_msg){0,0,0x9f,60,100}));}
    assert(!uxQueueMessagesWaiting(midi_rx)&&atomic_load(&midi_drop)==initial_drops&&atomic_load(&midi_prefilter[0])-initial_filtered==20000);
    for(unsigned i=0;i<48;i++)assert(rtal_host_midi_rx((jovi_midi_msg){0,0,0x92,60,100}));
    old=note_count;midi_service();assert(note_count-old==12&&uxQueueMessagesWaiting(midi_rx)==36);
    while(uxQueueMessagesWaiting(midi_rx))midi_service();assert(note_count-old==48);
    atomic_store(&midi_bench_gate,1);for(unsigned i=0;i<1000;i++)assert(rtal_host_midi_rx((jovi_midi_msg){0,0,0x92,60,100}));
    assert(!uxQueueMessagesWaiting(midi_rx)&&atomic_load(&midi_bench_filter)==1000);atomic_store(&midi_bench_gate,0);
    assert(jovi_lib_init());jovi_lib_ready(1);playing=0;
    unsigned oldseq=mock_seq_calls;command("@PCEDIT 123 0 13 1 9"); /* active ID may have changed */
    char pc_cmd[96];snprintf(pc_cmd,sizeof pc_cmd,"@PCEDIT 123 %u 13 1 9",active_id);command(pc_cmd);assert(mock_seq_calls>=oldseq+1);
    oldseq=mock_seq_calls;snprintf(pc_cmd,sizeof pc_cmd,"@PCEDIT 124 %u 13 1 9",active_id);command(pc_cmd);assert(mock_seq_calls==oldseq);
    uint8_t raw[240]={0};memcpy(raw,"RR02",4);snprintf(pc_cmd,sizeof pc_cmd,"@PCPUT 126 %u PC TEST",jovi_crc(raw,240));command(pc_cmd);assert(pc_upload);
    command("@PCCHUNK 30 00");assert(!pc_upload);command("@PCCOMMIT");assert(!jovi_lib_busy());
    snprintf(pc_cmd,sizeof pc_cmd,"@PCPUT 126 %u PC TEST",jovi_crc(raw,240));command(pc_cmd);
    for(unsigned i=0;i<240;i+=30){char hx[61];jovi_pc_hex(hx,raw+i,30);snprintf(pc_cmd,sizeof pc_cmd,"@PCCHUNK %u %s",i,hx);command(pc_cmd);assert(pc_offset==i+30);}
    command("@PCCOMMIT");assert(jovi_lib_busy());jovi_record pc_job;assert(jovi_lib_take(&pc_job));assert(pc_job.slot==126&&!memcmp(pc_job.data,raw,240));jovi_lib_finish(1);library_commit();assert(jovi_lib_get(126));
    command("@PCPUT 126 0 PC TEST");assert(!pc_upload);
    puts("PC PROTOCOL PASS guarded edit, stale context, invalid chunk, CRC upload, empty slot protection");
    /* Actual PC dispatcher: record hash changes must not reject absolute mixer values. */
    rtal_panel_apply((rtal_panel_event_t){RTAL_MIX,32,0});
    unsigned n_ok=pc_mix_ok,n_ref=pc_mix_refused;uint32_t ep=pc_epoch;unsigned slot0=active_id;
    for(unsigned a=0;a<6;a++)for(unsigned v=0;v<=100;v++){
        mock_context++;snprintf(pc_cmd,sizeof pc_cmd,"@PCMIX %lu %u %u %u",(unsigned long)ep,slot0,a,v);command(pc_cmd);
        assert(a==5?volume==v:level_part==a&&level_value==v);
    }
    assert(pc_mix_ok==n_ok+606&&pc_mix_refused==n_ref);
    snprintf(pc_cmd,sizeof pc_cmd,"@PCMIX %lu %u 16 1",(unsigned long)ep,slot0);command(pc_cmd);assert(mock_mute==1);
    snprintf(pc_cmd,sizeof pc_cmd,"@PCMIX %lu %u 26 1",(unsigned long)ep,slot0);command(pc_cmd);assert(mock_solo==4);
    snprintf(pc_cmd,sizeof pc_cmd,"@PCMIX %lu %u 32 0",(unsigned long)ep,slot0);command(pc_cmd);assert(!mock_mute&&!mock_solo);
    n_ref=pc_mix_refused;
    snprintf(pc_cmd,sizeof pc_cmd,"@PCMIX %lu %u 0 101",(unsigned long)ep,slot0);command(pc_cmd);
    snprintf(pc_cmd,sizeof pc_cmd,"@PCMIX %lu %u 6 50",(unsigned long)ep,slot0);command(pc_cmd);
    snprintf(pc_cmd,sizeof pc_cmd,"@PCMIX %lu %u 0 50",(unsigned long)ep,(slot0+1)%160);command(pc_cmd);
    assert(pc_mix_refused==n_ref+3);
    // Same-slot reload must invalidate queued faders as well as a different program.
    assert(library_load(slot0,0));assert(pc_epoch!=ep);
    snprintf(pc_cmd,sizeof pc_cmd,"@PCMIX %lu %u 0 50",(unsigned long)ep,slot0);command(pc_cmd);assert(pc_mix_refused==n_ref+4);
    ep=pc_epoch;bench.active=1;snprintf(pc_cmd,sizeof pc_cmd,"@PCMIX %lu %u 0 50",(unsigned long)ep,slot0);command(pc_cmd);assert(pc_mix_refused==n_ref+5);bench.active=0;
    library_write(0,125,0,"PC LOCK TEST",0);assert(jovi_lib_busy());command(pc_cmd);assert(pc_mix_refused==n_ref+6);assert(jovi_lib_take(&pc_job));jovi_lib_finish(1);library_commit();assert(pc_epoch!=ep);
    unsigned ed=pc_edit_ok;unsigned er=pc_edit_refused;
    snprintf(pc_cmd,sizeof pc_cmd,"@PCEDIT2 %lu 123 %u 0 5 0",(unsigned long)pc_epoch,active_id);command(pc_cmd);assert(pc_edit_ok==ed+1);
    snprintf(pc_cmd,sizeof pc_cmd,"@PCEDIT2 %lu 123 %u 13 1 9",(unsigned long)pc_epoch,active_id);command(pc_cmd);assert(pc_edit_refused==er+1);
    snprintf(pc_cmd,sizeof pc_cmd,"@PCEDIT2 %lu %lu %u 13 1 9",(unsigned long)ep,(unsigned long)mock_context,active_id);command(pc_cmd);assert(pc_edit_refused==er+2);
    puts("PC FIX2 HOST PASS 606 absolute mixer values across changing record hashes, explicit mute/solo/all, invalid ranges, program/recall/bench/SD guards, scoped page and strict sequence");
    mock_context=123;mock_seq_calls=0;
    /* New library commands run through the production audio-owner dispatcher. */
    assert(jovi_lib_init());jovi_lib_ready(1);midi_settings(0,1);playing=0;
    library_write(0,7,0,"USER SEVEN",0);assert(jovi_lib_busy());jovi_record job;assert(jovi_lib_take(&job));assert(job.slot==7&&job.present);unsigned blocked=lib_lock_reject;
    input(0,0x90,60,100);assert(lib_lock_reject==blocked+1);jovi_lib_finish(1);library_commit();assert(active_id==39&&jovi_lib_selected()==39);
    input(0,0xb0,32,1);input(0,0xc0,7,0);assert(active_id==39);input(1,0xc0,4,0);assert(active_id==4);input(0,0xc0,127,0);assert(active_id==4);input(0,0xc0,7,0);assert(active_id==39);
    input(0,0xb0,32,0);input(0,0xc0,15,0);assert(active_id==15&&loaded==15);input(0,0xc0,31,0);assert(active_id==31&&loaded==31);input(0,0xc0,32,0);assert(active_id==31);for(unsigned i=1;i<=8;i++)assert(rtal_host_midi_rx((jovi_midi_msg){0,0,0xc0,i,0}));unsigned beforepc=midi_pc_coalesced;midi_service();assert(active_id==8&&midi_pc_coalesced==beforepc+7);
    library_write(1,127,7,NULL,0);assert(jovi_lib_take(&job));jovi_lib_finish(1);library_commit();assert(jovi_lib_get(127));
    library_write(2,127,0,"RENAMED",0);assert(jovi_lib_take(&job));jovi_lib_finish(1);library_commit();assert(!strcmp(jovi_lib_get(127)->name,"RENAMED"));
    library_write(3,127,0,NULL,0);assert(jovi_lib_take(&job));jovi_lib_finish(1);library_commit();assert(!jovi_lib_get(127));
    { char buf[64];unsigned ac=seq_accepted,ref=seq_refused;snprintf(buf,sizeof buf,"@PANEL %u 2 %u",RTAL_SEQUENCE,active_id*16+9);command(buf);assert(seq_accepted==ac+1&&mock_seq_calls==1);snprintf(buf,sizeof buf,"@PANEL %u 2 %u",RTAL_SEQUENCE,(active_id+1)*16+9);command(buf);assert(seq_refused==ref+1&&mock_seq_calls==1);snprintf(buf,sizeof buf,"@PANEL %u 2 %u",RTAL_SEQUENCE,active_id*16+8);command(buf);assert(seq_refused==ref+2&&mock_seq_calls==2);puts("SEQ HOST GUARD PASS active library ID and page guard");}
    rtal_midi_mute(0,1);rtal_mix_solo(2,1);volume=12;unsigned oldmute=mock_mute,oldsolo=mock_solo;
    bench_begin(0,0,31,2,512);assert(bench.active&&!mock_mute&&!mock_solo&&volume==70);bench_abort();assert(!bench.active&&mock_mute==oldmute&&mock_solo==oldsolo&&volume==12);
    puts("BENCH MIX ISOLATION MOCK PASS restore mute/solo/master on abort");
    reports=xQueueCreate(12,RTAL_REPORT_SIZE);active_id=loaded=6;jovi_lib_select(6);playing=0;
    mock_auto=0;command("@VALIDATE");assert(!validation.active);drain_reports();mock_auto=1;
    playing=1;command("@VALIDATE");assert(!validation.active);drain_reports();playing=0;
    validation_mock(3,0,1,0);validation_mock(1,1,2,0);validation_mock(2,0,1,0);validation_mock(1,0,2,1);
    command("@VALIDATE");drain_reports();assert(validation.active);command("@VALIDATE STATUS");drain_reports();command("@STOP");assert(validation.outcome==3&&!bench.active&&!validation.active&&!atomic_load(&midi_bench_gate));drain_reports();
    puts("VALIDATION HOST MOCK PASS 192+96+96+96 case transitions, strict late failure and transition write error, cache scan, restored setup/mix, AUTO/idle guards, status and STOP");
    puts("LIB HOST MOCK PASS save, write lock, independent DIN/USB CC32, PC, empty slot, 8-PC coalescing, copy/rename/delete");
    puts("MIDI RX STRESS PASS 20000 irrelevant messages, 48 relevant FIFO, 1000 benchmark-filtered, overflow release recovery");
    puts("MIDI HOST MOCK PASS channel/base routing, PC, section/mute, one learned CC port/channel, selected clock source, start/stop/continue/timeout, INT TX, overflow recovery, benchmark isolation");
}
