/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/orrery_bridge.h"
#include "../src/rtal_panel.h"
#include "../src/rtal_knob_ui.h"
#include <string.h>
#include <assert.h>
#include "../src/rtal_pcm.h"
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include <stdatomic.h>
#include <sched.h>
static uint64_t frames;
static uint32_t ms(void){return frames*1000/44100;}
static uint32_t ticks(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint32_t)((uint64_t)t.tv_sec*1000000000+t.tv_nsec);}
static void logmsg(const char *s){puts(s);}
static void lognum(const char*s,uint32_t v){printf("%s %u\n",s,v);}
static void fill(int32_t x,int32_t y,int32_t w,int32_t h,uint16_t c){rtal_panel_fill(x,y,w,h,c);}
static void text(int32_t x,int32_t y,int32_t w,uint32_t b,const char*s,uint16_t c,uint32_t center){rtal_panel_text(x,y,w,b,s,c,center);}
static void led(uint32_t a,uint32_t b){rtal_panel_led(a,b);}
static void base(uint32_t n){}
static uint32_t rnd(void){static uint32_t r=1;return r=r*1664525u+1013904223u;}
static int load(void*p,uint32_t n){return 1;}
static void save(const void*p,uint32_t n){}
static int bl(uint32_t i,void*p,uint32_t n){return -1;}
static int bs(uint32_t i,const void*p,uint32_t n){return -1;}
static pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv=PTHREAD_COND_INITIALIZER;
static atomic_int outstanding,quit;
static void(*fn)(uint32_t);static uint32_t arg;
static void* worker(void*unused){for(;;){pthread_mutex_lock(&m);while(!atomic_load(&outstanding)&&!atomic_load(&quit))pthread_cond_wait(&cv,&m);if(atomic_load(&quit)){pthread_mutex_unlock(&m);return NULL;}void(*f)(uint32_t)=fn;uint32_t a=arg;pthread_mutex_unlock(&m);f(a);atomic_store(&outstanding,0);}}
static int run(void(*f)(uint32_t),uint32_t a){pthread_mutex_lock(&m);assert(!atomic_load(&outstanding));fn=f;arg=a;atomic_store(&outstanding,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);return 1;}
static int wait(void){while(atomic_load(&outstanding))sched_yield();return 0;}
static const hb_host_t HOST={.abi=HB_ABI,.size=sizeof(hb_host_t),.board=HB_BOARD_FM1,.ms=ms,.ticks=ticks,.log=logmsg,.log_u32=lognum,.fill=fill,.text=text,.led=led,.rand=rnd,.load=load,.save=save,.bank_load_n=bl,.bank_save_n=bs,.c1_run=run,.c1_wait=wait,.key_base=base};
static int peak, stereo;
static unsigned captured=0;
static rtal_panel_frame_t benchmark_panel;
static void advance(unsigned n){for(unsigned j=0;j<n;j++){int32_t out[512]={0};orrery_module.draw(0);rtal_render(out,256);if((frames/256)%17==0){rtal_panel_capture(&benchmark_panel);assert(!benchmark_panel.overflow);captured++;}frames+=256;for(unsigned i=0;i<512;i++){int v=abs(out[i]);if(v>peak)peak=v;}for(unsigned i=0;i<512;i+=2)if(out[i]!=out[i+1]){stereo++;break;}}}
int main(int argc,char **argv){
unsigned original=argc>1 && atoi(argv[1])==0; unsigned measured=argc>2?(unsigned)atoi(argv[2]):512; assert(measured>0 && measured<=16384);
for(int32_t v=-32768;v<=32767;v++)for(unsigned g=0;g<=100;g++)assert(rtal_pcm_scale(v,g)==(int32_t)((int64_t)v*65536*g/100)); puts("PCM EXACT PASS 6619136 combinations");
assert(!rtal_memory_ready());assert(rtal_memory_prepare());assert(rtal_memory_prepare());assert(rtal_memory_ready());assert(rtal_memory_internal_bytes()+rtal_memory_psram_bytes()==rtal_memory_bytes());printf("MEMORY ALLOCATION PASS bytes=%u (native malloc, not ESP placement)\n",rtal_memory_bytes());
static rtal_panel_frame_t a,b;a.count=b.count=1;a.seq=1;b.seq=2;b.work_max=6000;assert(rtal_panel_visual_equal(&a,&b,0));assert(!rtal_panel_visual_equal(&a,&b,1));b.work_max=0;b.op[1].color=123;assert(rtal_panel_visual_equal(&a,&b,0));b.op[0].color=123;assert(!rtal_panel_visual_equal(&a,&b,0));b.op[0].color=0;b.running=1;assert(!rtal_panel_visual_equal(&a,&b,0));b.running=0;b.bench=1;assert(!rtal_panel_visual_equal(&a,&b,0));b.bench=0;b.tempo=120;assert(!rtal_panel_visual_equal(&a,&b,0));b.tempo=0;b.count=2;assert(!rtal_panel_visual_equal(&a,&b,0));puts("VISUAL EQUALITY PASS");
rtal_resource_mode(!original);pthread_t th;assert(!pthread_create(&th,NULL,worker,NULL));assert(!orrery_module.init(&HOST));assert(rtal_setup_count()==32);
/* Export the real factory records for compatibility verification and portable artist files. */
if(argc>4&&!strcmp(argv[3],"catalog")){
    FILE*f=fopen(argv[4],"wb");assert(f);uint8_t raw[240];
    for(unsigned p=0;p<rtal_setup_count();p++){rtal_factory_recall(p);advance(172);rtal_record_export(raw);assert(rtal_pc_record_valid(raw));assert(fwrite(raw,sizeof raw,1,f)==1);}
    fclose(f);printf("FACTORY RECORD EXPORT PASS %u records\n",rtal_setup_count());
    pthread_mutex_lock(&m);atomic_store(&quit,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);pthread_join(th,NULL);return 0;
}
/* Native musical coverage: real playback, automatic backing order and short audition PCM.
 * No claim of ESP timing or subjective sound quality. Args: artist DIR FIRST LAST. */
if(argc>6&&!strcmp(argv[3],"artist")){
    unsigned first=atoi(argv[5]),last=atoi(argv[6]);assert(first>=15&&last<=30&&first<=last);
    for(unsigned p=first;p<=last;p++){
        rtal_stop();rtal_panic();advance(344);rtal_factory_recall(p);advance(344);
        static rtal_panel_frame_t f;rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,10,0});advance(2);rtal_panel_capture(&f);
        unsigned backing=f.sequence.mode==SEQ_ORDER,bpm=f.tempo,ordered=f.sequence.on;
        if(backing)assert(ordered);
        uint8_t before[240],after[240];rtal_record_export(before);assert(rtal_pc_record_valid(before));
        rtal_factory_recall(0);advance(172);assert(rtal_record_import(before));advance(344);rtal_record_export(after);assert(!memcmp(before+7,after+7,233)&&rtal_current_setup()==p);
        rtal_engine_diag_t a,b;rtal_diag(&a);rtal_play();
        char path[512];snprintf(path,sizeof path,"%s/P%02u.pcm",argv[4],p);FILE*outf=fopen(path,"wb");assert(outf);
        unsigned seen=0,clip=0,pk=0,recorded=0,looped=0;
        unsigned target=(12u*44100u+255u)/256u;
        unsigned max=backing?(unsigned)(60u*44100u*4u*64u/(bpm*256u)) : target+344u;
        for(unsigned j=0;j<max;j++){
            int32_t out[512]={0};int16_t pcm[512];orrery_module.draw(0);rtal_render(out,256);frames+=256;
            if(j%17==0){rtal_panel_capture(&f);assert(!f.overflow);if(f.running&&f.section<4){if(seen==15&&f.section==0)looped=1;seen|=1u<<f.section;}}
            for(unsigned k=0;k<512;k++){int32_t v=out[k];if(v>32767||v< -32768)clip++;if(v>32767)v=32767;if(v< -32768)v=-32768;unsigned z=v<0?-v:v;if(z>pk)pk=z;pcm[k]=(int16_t)v;}
            if(f.running&&(!backing||f.section==1)&&recorded<target){assert(fwrite(pcm,sizeof pcm,1,outf)==1);recorded++;}
            if(recorded==target&&(!backing||looped))break;
        }
        fclose(outf);rtal_diag(&b);assert(recorded==target&&pk>=32&&!clip&&b.running);
        assert(!backing||(seen==15&&looped));
        assert(b.command_errors==a.command_errors&&b.event_errors==a.event_errors&&b.rejected==a.rejected&&b.rejected_notes==a.rejected_notes&&b.seq_faults==a.seq_faults&&b.seq_dropped==a.seq_dropped&&b.backend_errors==a.backend_errors&&b.parallel_fallbacks==a.parallel_fallbacks&&b.clipped==a.clipped&&b.clamped==a.clamped);
        printf("ARTIST P%02u %s BPM=%u BACKING=%u SECTION_MASK=%02x LOOP=%u PEAK=%u CLIP=%u PCM_BLOCKS=%u PASS\n",p,rtal_setup_name(p),bpm,backing,seen,looped,pk,clip,recorded);fflush(stdout);
    }
    rtal_stop();rtal_panic();advance(172);pthread_mutex_lock(&m);atomic_store(&quit,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);pthread_join(th,NULL);return 0;
}
if(argc>4&&!strcmp(argv[3],"bootrestore")){
    uint8_t r[240],after[240];FILE*f=fopen(argv[4],"rb");assert(f&&fread(r,240,1,f)==1);fclose(f);
    assert(rtal_midi_prepare());advance(8);unsigned waitblocks=8;while(!rtal_midi_quiet()&&waitblocks<1720){advance(1);waitblocks++;}assert(rtal_midi_quiet());assert(rtal_record_import(r));advance(344);rtal_record_export(after);assert(!memcmp(r+8,after+8,232));rtal_engine_diag_t d;rtal_diag(&d);assert(!d.rejected&&!d.command_errors&&!d.event_errors&&!d.running);
    pthread_mutex_lock(&m);atomic_store(&quit,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);pthread_join(th,NULL);printf("BOOT RESTORE PASS initial engine drained after %u blocks, restored musical bytes and no command/event errors\n",waitblocks);return 0;
}advance(172);unsigned pass=0,fail=0;
if(argc>3&&!strcmp(argv[3],"validationrestore")){
    uint8_t before[240],after[240];assert(rtal_midi_prepare());
    for(unsigned p=0;p<32;p++){
        rtal_factory_recall(p);advance(172);rtal_mix_level(0,37+p,0);rtal_mix_level(2,89-p,0);rtal_midi_tempo(100+p);advance(16);
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,7,0}));advance(2);
        rtal_midi_mute(0,1);rtal_mix_solo(2,1);advance(16);unsigned m,s;rtal_mix_flags(&m,&s);assert(m==1&&s==4);
        assert(rtal_midi_quiet());rtal_record_export(before);assert(rtal_pc_record_valid(before));
        rtal_panel_apply((rtal_panel_event_t){RTAL_MIX,32,0});rtal_stop();rtal_panic();advance(172);
        rtal_factory_recall((p+1)%32);advance(172);rtal_play();advance(172);rtal_stop();rtal_panic();
        assert(rtal_record_import(before));rtal_midi_mute(0,1);rtal_mix_solo(2,1);advance(172);
        rtal_record_export(after);rtal_mix_flags(&m,&s);assert(m==1&&s==4&&rtal_midi_quiet()&&rtal_current_setup()==p);
        assert(!memcmp(before,after,4)&&!memcmp(before+7,after+7,233));
        rtal_panel_apply((rtal_panel_event_t){RTAL_MIX,32,0});advance(8);
    }
    rtal_engine_diag_t d;rtal_diag(&d);assert(!d.rejected&&!d.command_errors&&!d.event_errors&&!d.backend_errors&&!d.owned_notes);
    pthread_mutex_lock(&m);atomic_store(&quit,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);pthread_join(th,NULL);
    puts("VALIDATION RESTORE ENGINE PASS 32 edited setups, musical bytes, tempo, mixer flags, stopped and no engine errors");return 0;
}
if(argc>3&&!strcmp(argv[3],"library")){
    uint8_t factory_data[240],edited[240],restored[240];unsigned checks=0;
    assert(rtal_midi_prepare());
    for(unsigned p=0;p<32;p++){
        rtal_factory_recall(p);advance(172);rtal_record_export(factory_data);
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,5,0}));advance(2);rtal_panel_capture(&benchmark_panel);
        int v=atoi(rtal_knob_read(&benchmark_panel,0,0).value),delta=v<90?5:-5;
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PARAM_STEP,HB_ENC_KNOB1,delta}));advance(2);
        rtal_midi_tempo(121+p);advance(2);
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,9,0}));advance(2);
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_KNOB1,1}));advance(2);
        rtal_record_export(edited);assert(memcmp(edited,factory_data,240));
        if(p==6&&argc>4){FILE*f=fopen(argv[4],"wb");assert(f&&fwrite(edited,240,1,f)==1);fclose(f);}
        rtal_factory_recall((p+1)%32);advance(172);
        assert(rtal_record_import(edited));advance(172);rtal_record_export(restored);
        assert(rtal_current_setup()==p);assert(!memcmp(edited+7,restored+7,233));
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,5,0}));advance(2);rtal_panel_capture(&benchmark_panel);
        assert(atoi(rtal_knob_read(&benchmark_panel,0,0).value)==v+delta&&benchmark_panel.tempo==121+p);
        rtal_factory_recall(p);advance(172);rtal_record_export(restored);assert(!memcmp(factory_data+7,restored+7,233));
        rtal_engine_diag_t d;rtal_diag(&d);assert(!d.rejected&&!d.release_refused&&!d.command_errors&&!d.event_errors&&!d.backend_errors&&!d.owned_notes);checks++;
    }
    rtal_factory_recall(6);advance(172);rtal_play();advance(172);rtal_factory_recall(5);rtal_library_restart();advance(344);rtal_engine_diag_t d;rtal_diag(&d);assert(d.running&&!d.command_errors&&!d.event_errors);rtal_stop();rtal_panic();advance(172);
    rtal_record_export(edited);edited[0]=0;assert(!rtal_record_import(edited));assert(rtal_current_setup()==5);
    rtal_play();advance(172);for(unsigned p=0;p<32;p++){unsigned run=rtal_library_running();assert(run);rtal_factory_recall(p);if(run)rtal_library_restart();advance(1);}advance(344);rtal_diag(&d);assert(d.running&&rtal_current_setup()==31&&!d.command_errors&&!d.event_errors&&!d.rejected);rtal_stop();rtal_panic();advance(172);puts("RAPID RECALL PASS 32 consecutive factory selections, transport intent preserved");
    pthread_mutex_lock(&m);atomic_store(&quit,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);pthread_join(th,NULL);
    printf("LIB ENGINE PASS %u factory/edited record roundtrips (240-byte RR02), exact MIX/tempo/sequence restore, protected factory reload, live restart, invalid record rejection\n",checks);return 0;
}
/* Physical MIDI routing regression using actual engine, not host mocks. */
if(argc>3&&!strcmp(argv[3],"midi")){
    assert(rtal_midi_prepare());rtal_stop();rtal_panic();advance(172);rtal_load(6);advance(344);
    rtal_engine_diag_t before,after;rtal_resource_t r;rtal_diag(&before);
    assert(rtal_midi_note(0,0,0,60,100));assert(rtal_midi_note(1,0,0,60,100));advance(2);rtal_resource(&r);assert(r.owned[1]==2);
    assert(rtal_midi_note(0,0,0,60,0));advance(2);rtal_resource(&r);assert(r.owned[1]==1);
    rtal_midi_release(1,0,0);advance(2);rtal_resource(&r);assert(r.owned[1]==0);
    for(unsigned port=0;port<2;port++)for(unsigned part=0;part<5;part++){
        assert(rtal_midi_note(port,part,part,part==3?36:60,100));advance(4);
        assert(rtal_midi_note(port,part,part,part==3?36:60,0));advance(4);
    }
    rtal_midi_note(0,2,2,60,100);advance(2);rtal_resource(&r);assert(r.owned[2]==1);
    rtal_midi_cc(0,2,2,64,127);advance(2);rtal_midi_note(0,2,2,60,0);advance(2);rtal_resource(&r);assert(r.owned[2]==1);
    rtal_midi_cc(0,2,2,64,0);advance(2);rtal_resource(&r);assert(r.owned[2]==0);
    rtal_midi_level(2,64);advance(8);rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,5,0});advance(2);rtal_panel_capture(&benchmark_panel);
    assert(atoi(rtal_knob_read(&benchmark_panel,0,0).value)==50);
    rtal_midi_tempo(123);advance(8);rtal_panel_capture(&benchmark_panel);assert(benchmark_panel.tempo==123);
    rtal_play();advance(344);uint32_t q;unsigned u,run;rtal_midi_position(&q,&u,&run);assert(run);rtal_stop();advance(4);rtal_midi_position(&q,&u,&run);assert(!run);uint32_t oldq=q;unsigned oldu=u;rtal_midi_continue();advance(4);rtal_midi_position(&q,&u,&run);assert(run&&(q>oldq||u>oldu));
    rtal_stop();rtal_midi_clear();advance(172);rtal_diag(&after);assert(!after.command_errors&&!after.event_errors&&!after.backend_errors&&!after.owned_notes);
    /* FIX1 capacity: real engine, sustained retriggers, two port ownership,
       FX/strings poly limits, mono owner reserve and internal arrangement. */
    rtal_resource_t cap_before,cap_after;rtal_resource(&cap_before);
    for(unsigned i=0;i<160;i++){
        rtal_midi_cc(0,2,2,64,127);assert(rtal_midi_note(0,2,2,60,100));advance(1);
        assert(rtal_midi_note(0,2,2,60,0));advance(1);
    }
    rtal_resource(&r);assert(r.owned[2]==1);
    rtal_midi_cc(0,2,2,64,0);advance(2);rtal_resource(&r);assert(r.owned[2]==0);
    for(unsigned i=0;i<24;i++){assert(rtal_midi_note(0,2,2,48+i,100));advance(1);}
    rtal_resource(&r);assert(r.voices[2]<=r.cap[2]&&r.owned[2]<=r.cap[2]);
    for(unsigned i=0;i<16;i++){assert(rtal_midi_note(1,4,4,48+i,100));advance(1);}
    rtal_resource(&r);assert(r.voices[4]<=r.cap[4]&&r.owned[4]<=r.cap[4]);
    rtal_midi_clear();advance(4);
    for(unsigned i=0;i<128;i++){assert(rtal_midi_note(0,1,1,i,100));advance(1);}
    rtal_resource(&r);assert(r.owned[0]<=96);
    rtal_midi_clear();advance(4);
    rtal_play();advance(344);
    for(unsigned i=0;i<24;i++){assert(rtal_midi_note(0,2,2,48+i,80));assert(rtal_midi_note(1,4,4,48+i,80));advance(1);}
    advance(512);rtal_stop();rtal_midi_clear();advance(172);
    rtal_diag(&after);rtal_resource(&cap_after);
    printf("MIDI CAPACITY STRESS DENIED=%u RECLAIMED=%u CMD_ERR=%u EVT_ERR=%u NOTE_REJECT=%u BACKEND=%u OWNED=%u MIX_CLIP=%u\n",cap_after.denied-cap_before.denied,cap_after.reclaimed-cap_before.reclaimed,after.command_errors,after.event_errors,after.rejected_notes,after.backend_errors,after.owned_notes,after.clipped);
    assert(cap_after.denied>cap_before.denied&&!after.command_errors&&!after.event_errors&&!after.rejected_notes&&!after.backend_errors&&!after.owned_notes);
    pthread_mutex_lock(&m);atomic_store(&quit,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);pthread_join(th,NULL);
    puts("MIDI ENGINE PASS 2 sources x 5 parts, independent same-pitch release, sustain, MIX CC, tempo and continue; zero engine errors");return 0;
}
if(argc>3&&!strcmp(argv[3],"sequence")){
    static rtal_panel_frame_t f;unsigned count[7]={0},selects=0,edits=0,roundtrips=0;uint8_t edited[240],restored[240];
    const unsigned pages[]={4,9,10,8};
    for(unsigned p=0;p<32;p++){
        rtal_factory_recall(p);advance(172);
        for(unsigned j=0;j<4;j++){
            unsigned pg=pages[j];assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,pg,0}));advance(2);rtal_panel_capture(&f);
            unsigned mode=f.sequence.mode;assert(mode<=SEQ_FX);count[mode]++;
            if(!mode){assert(!rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,0,pg}));continue;}
            assert(!rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,0,(pg+1)%12}));
            assert(!rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,254,pg}));
            for(unsigned k=0;k<f.sequence.count;k++){
                assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,k,pg}));rtal_panel_capture(&f);assert(f.sequence.cursor==k);selects++;
            }
            if(mode==SEQ_CHORD&&f.sequence.bars){for(unsigned k=0;k<2;k++){assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,SEQ_BARS+k,pg}));advance(2);rtal_panel_capture(&f);assert(f.sequence.bars==k+1);edits++;}}
            if(mode==SEQ_LEAD||mode==SEQ_BASS){
                for(unsigned k=0;k<4;k++){
                    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,SEQ_PATTERN+k,pg}));rtal_panel_capture(&f);assert(f.sequence.pattern==k);edits++;
                    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,0,pg}));
                    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,SEQ_REST,pg}));advance(2);rtal_panel_capture(&f);assert(!strcmp(f.sequence.label[0],"REST")&&f.sequence.cursor==1);edits++;
                    if(f.sequence.count<16)assert(!rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,f.sequence.count,pg}));
                }
            }
            if(mode==SEQ_SONG){assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,0,pg}));for(unsigned k=1;k<=4;k++){assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,SEQ_ASSIGN+k,pg}));advance(2);rtal_panel_capture(&f);assert(f.sequence.label[0][0]=='A'+k-1);edits++;}unsigned on=f.sequence.on;assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,SEQ_TOGGLE,pg}));advance(2);rtal_panel_capture(&f);assert(f.sequence.on!=on);edits++;}
            if(mode==SEQ_ORDER){for(unsigned k=0;k<4;k++){assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,SEQ_SECTION+k,pg}));rtal_panel_capture(&f);assert(f.sequence.section==k);edits++;}for(unsigned k=0;k<7;k++){unsigned flags=f.sequence.flags;assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,SEQ_LAYER+k,pg}));advance(2);rtal_panel_capture(&f);assert(f.sequence.flags==(flags^(1u<<k)));edits++;}unsigned on=f.sequence.on;assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,SEQ_TOGGLE,pg}));advance(2);rtal_panel_capture(&f);assert(f.sequence.on!=on);edits++;}
            if(mode==SEQ_FX){assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,SEQ_FX_OFF,pg}));advance(2);rtal_panel_capture(&f);assert(!strcmp(f.sequence.label[f.sequence.cursor],"--"));edits++;}
        }
        rtal_record_export(edited);rtal_factory_recall((p+1)%32);advance(172);assert(rtal_record_import(edited));advance(172);rtal_record_export(restored);assert(!memcmp(edited+7,restored+7,233));roundtrips++;
    }
    rtal_engine_diag_t d;rtal_diag(&d);assert(!d.rejected&&!d.command_errors&&!d.event_errors&&!d.seq_faults&&!d.backend_errors);
    rtal_factory_recall(6);advance(344);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,9,0}));advance(2);rtal_panel_capture(&f);assert(f.sequence.mode==SEQ_BASS);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PARAM_STEP,HB_ENC_KNOB4,-2}));advance(2);rtal_panel_capture(&f);assert(f.sequence.count==8&&!rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,8,9}));
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PARAM_STEP,HB_ENC_KNOB4,1}));advance(2);rtal_panel_capture(&f);assert(f.sequence.count==12&&!rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,12,9}));
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PARAM_STEP,HB_ENC_KNOB4,1}));advance(2);rtal_panel_capture(&f);assert(f.sequence.count==16&&rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,15,9}));
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,8,0}));advance(2);rtal_panel_capture(&f);
    for(unsigned i=0;i<32&&f.sequence.mode;i++){assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_ALGORITHM,1}));advance(2);rtal_panel_capture(&f);}
    assert(f.sequence.mode==SEQ_NONE&&!rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,0,8}));puts("SEQUENCE SPECIAL PASS 8/12/16 bass length bounds and FX triplets not editable as events");
    rtal_factory_recall(6);advance(344);rtal_play();advance(344);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,9,0}));advance(2);rtal_panel_capture(&f);assert(f.running);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,SEQ_PATTERN+1,9}));assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,0,9}));assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,SEQ_REST,9}));advance(64);rtal_panel_capture(&f);assert(f.running&&f.sequence.pattern==1&&!strcmp(f.sequence.label[0],"REST"));
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,10,0}));advance(2);rtal_panel_capture(&f);if(f.sequence.mode==SEQ_ORDER){unsigned flags=f.sequence.flags;assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,SEQ_LAYER,10}));advance(64);rtal_panel_capture(&f);assert(f.running&&f.sequence.flags==(flags^1u));assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,SEQ_LAYER,10}));advance(64);}else{assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,0,10}));assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,SEQ_ASSIGN+2,10}));advance(64);rtal_panel_capture(&f);assert(f.running&&f.sequence.label[0][0]=='B');}
    rtal_stop();rtal_panic();advance(172);rtal_diag(&d);assert(!d.rejected&&!d.command_errors&&!d.event_errors&&!d.seq_faults&&!d.backend_errors&&!d.owned_notes);puts("SEQUENCE LIVE PASS P06 pattern/rest and arrangement edit while playing, no engine errors");
    printf("SEQUENCE ENGINE PASS modes NONE/CHORD/LEAD/BASS/SONG/ORDER/FX=%u/%u/%u/%u/%u/%u/%u, %u direct selections, %u actual edit checks, %u 240-byte record roundtrips\n",count[0],count[1],count[2],count[3],count[4],count[5],count[6],selects,edits,roundtrips);
    pthread_mutex_lock(&m);atomic_store(&quit,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);pthread_join(th,NULL);return 0;
}

/* Mixer tests exercise the production bridge against the real engine. */
if(argc>3&&!strcmp(argv[3],"mixer")){
    static rtal_panel_frame_t f;unsigned levels=0,macros=0,masks=0;rtal_engine_diag_t before,after;
    assert(rtal_midi_prepare());advance(344);rtal_diag(&before);
    for(unsigned setup=0;setup<32;setup++){
        rtal_factory_recall(setup);advance(344);rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,5,0});advance(8);rtal_panel_capture(&f);
        uint8_t prior[5];memcpy(prior,f.mix_level,5);
        for(unsigned p=0;p<5;p++){
            const int targets[]={0,1,37,100};
            for(unsigned k=0;k<4;k++){
                assert(rtal_panel_apply((rtal_panel_event_t){RTAL_MIX,p,targets[k]}));advance(8);rtal_panel_capture(&f);assert(f.mix_level[p]==targets[k]);levels++;
                const int deltas[]={1,2,5,10,-10,-5,-2,-1};
                for(unsigned j=0;j<8;j++){int expected=(int)f.mix_level[p]+deltas[j];if(expected<0)expected=0;if(expected>100)expected=100;
                    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_MIX,8+p,deltas[j]}));advance(8);rtal_panel_capture(&f);assert(f.mix_level[p]==expected);levels++;}
            }
            assert(rtal_panel_apply((rtal_panel_event_t){RTAL_MIX,p,prior[p]}));advance(8);
        }
        rtal_panel_capture(&f);assert(!memcmp(f.mix_level,prior,5));
        rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,11,0});advance(8);
        for(unsigned k=0;k<4;k++)for(unsigned v=0;v<=127;v+=v==0?64:63){rtal_mix_macro(k,v);advance(8);rtal_panel_capture(&f);int val=(v*100+63)/127;assert(atoi(rtal_knob_read(&f,k,0).value)==(k==1?val:val-50));macros++;}
    }
    rtal_factory_recall(6);advance(344);rtal_play();advance(344);rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,5,0});advance(8);rtal_panel_capture(&f);assert(f.running);
    for(unsigned p=0;p<5;p++){
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_MIX,16+p,0}));advance(16);rtal_panel_capture(&f);assert(f.mix_mute==(1u<<p));masks++;
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_MIX,16+p,0}));advance(16);rtal_panel_capture(&f);assert(!f.mix_mute);masks++;
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_MIX,24+p,0}));advance(16);rtal_panel_capture(&f);assert(f.mix_solo==(1u<<p));masks++;
        unsigned intended_m,intended_s;rtal_mix_flags(&intended_m,&intended_s);assert(!intended_m&&intended_s==(1u<<p));
    }
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_MIX,32,0}));advance(16);rtal_panel_capture(&f);assert(!f.mix_mute&&!f.mix_solo&&f.running);
    rtal_stop();rtal_panic();advance(344);rtal_factory_recall(6);advance(344);
    // Measured peak window, not a cosmetic fader value: play strings, then
    // mute and wait for gain smoothing. Return tails may remain on master.
    rtal_mix_level(2,100,0);advance(16);assert(rtal_midi_note(0,2,2,60,100));advance(172);
    rtal_panel_capture(&f);unsigned peak_seen=0;
    for(unsigned j=0;j<16;j++){int32_t out[512]={0};orrery_module.draw(0);rtal_render(out,256);frames+=256;}
    rtal_panel_capture(&f);peak_seen=f.mix_peak[2];assert(peak_seen>0);
    rtal_panel_capture(&f);assert(f.mix_peak[2]==0); /* no render since last snapshot */
    rtal_midi_mute(2,1);advance(172);rtal_panel_capture(&f);assert(f.mix_mute==4);
    for(unsigned j=0;j<16;j++){int32_t out[512]={0};orrery_module.draw(0);rtal_render(out,256);frames+=256;}
    rtal_panel_capture(&f);assert(f.mix_peak[2]==0);rtal_midi_mute(2,0);rtal_midi_clear();rtal_stop();advance(344);
    rtal_diag(&after);assert(after.command_errors==before.command_errors&&after.event_errors==before.event_errors&&after.rejected_notes==before.rejected_notes&&after.backend_errors==before.backend_errors&&!after.owned_notes);
    printf("MIX ENGINE PASS %u exact level checks, %u macro value checks, %u live mute/solo mask checks, peak window=%u then reset/mute zero; no new engine errors\n",levels,macros,masks,peak_seen);
    pthread_mutex_lock(&m);atomic_store(&quit,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);pthread_join(th,NULL);return 0;
}
/* Export real engine panel snapshots for the desktop GUI geometry mock. */
if(argc>4 && !strcmp(argv[3],"preview")){
    FILE *f=fopen(argv[4],"wb");assert(f);static rtal_panel_frame_t frame;
    for(unsigned p=0;p<32;p++){
        rtal_stop();rtal_panic();advance(172);rtal_load(p);advance(344);rtal_play();advance(344);
        for(unsigned page=0;page<12;page++){
            assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,page,0}));advance(2);memset(&frame,0,sizeof frame);rtal_panel_capture(&frame);frame.seq=1;frame.volume=70;assert(fwrite(&frame,sizeof frame,1,f)==1);
        }
    }
    fclose(f);rtal_stop();rtal_panic();advance(172);pthread_mutex_lock(&m);atomic_store(&quit,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);pthread_join(th,NULL);puts("PREVIEW SNAPSHOTS PASS 384");return 0;
}
/* Real engine values, not just GUI event counts. Each continuous control
 * receives +/-1/2/5/10 in displayed units, with clamp and round-trip checks. */
if(argc>3 && !strcmp(argv[3],"exactstep")){
    static rtal_panel_frame_t f;unsigned numeric=0, checks=0, bypage[12]={0}, fxchecks=0;
    const int steps[]={1,2,5,10};
    assert(!rtal_panel_apply((rtal_panel_event_t){RTAL_PARAM_STEP,HB_ENC_SELECT,1}));
    assert(!rtal_panel_apply((rtal_panel_event_t){RTAL_PARAM_STEP,HB_ENC_KNOB1,0}));
    assert(!rtal_panel_apply((rtal_panel_event_t){RTAL_PARAM_STEP,HB_ENC_KNOB1,17}));
    for(unsigned p=0;p<32;p++){
        rtal_stop();rtal_panic();advance(172);rtal_load(p);advance(344);
        for(unsigned page=0;page<12;page++){
            assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,page,0}));advance(2);rtal_panel_capture(&f);
            for(unsigned k=0;k<4;k++){
                rtal_knob_ui_t card=rtal_knob_read(&f,k,0);if(!card.enabled)continue;
                int lo=0,hi=100,include=0;
                if(page==0||page==1||page==2||page==3||page==5||page==6||page==7||page==11)include=1;
                if((page==1||page==2)&&k==0){lo=-50;hi=50;}
                if((page==2&&k==2)||(page==3&&k==0)){lo=40;hi=240;}
                if(page==2&&k==1){lo=50;hi=75;}
                if(page==11&&k!=1){lo=-50;hi=50;}
                if(page==4&&k==3&&!strcmp(card.label,"STRINGS"))include=1;
                if(page==8&&k==3)include=1;
                if(page==9&&k==2&&!strcmp(card.label,"GATE")){include=1;lo=10;}
                if(page==10&&k==0&&!strcmp(card.label,"ENERGY")){include=1;lo=-60;hi=60;}
                if(!include)continue;
                numeric++;bypage[page]++;
                for(unsigned j=0;j<4;j++){
                    int n=steps[j];card=rtal_knob_read(&f,k,0);int v=atoi(card.value);assert(v>=lo&&v<=hi);
                    // Test inward, back to original, then outward and clamp if needed.
                    int ds[3]={v+n<=hi?n:-n,v+n<=hi?-n:n,v<=(lo+hi)/2?-n:n};
                    for(unsigned q=0;q<3;q++){
                        v=atoi(rtal_knob_read(&f,k,0).value);int expected=v+ds[q];if(expected<lo)expected=lo;if(expected>hi)expected=hi;
                        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PARAM_STEP,HB_ENC_KNOB1+k,ds[q]}));advance(2);rtal_panel_capture(&f);
                        int actual=atoi(rtal_knob_read(&f,k,0).value);
                        if(actual!=expected){fprintf(stderr,"FAIL P%u page%u k%u %s old%d delta%d expected%d actual%d\n",p,page,k,card.label,v,ds[q],expected,actual);abort();}checks++;
                    }
                }
            }
        }
        // FX SHIFT cutoff is 0..99 displayed percent, resonance 0..100,
        // phasers are displayed as the actual 0..10 discrete levels.
        for(unsigned k=0;k<4;k++)for(unsigned j=0;j<4;j++)for(int dir=-1;dir<=1;dir+=2){
            rtal_panel_capture(&f);int v=atoi(rtal_knob_read(&f,k,1).value),hi=k==0?99:k==1?100:10;
            int expected=v+dir*steps[j];if(expected<0)expected=0;if(expected>hi)expected=hi;
            assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PARAM_STEP,(HB_ENC_KNOB1+k)|128,dir*steps[j]}));advance(2);rtal_panel_capture(&f);
            assert(f.page==11);assert(atoi(rtal_knob_read(&f,k,1).value)==expected);fxchecks++;
        }
    }
    printf("EXACT STEP PASS %u numeric setup/card combinations, %u actual value checks, %u FX SHIFT checks\n",numeric,checks,fxchecks);
    for(unsigned pg=0;pg<12;pg++)printf("PAGE %u numeric cards %u\n",pg,bypage[pg]);
    // Test original detent path still behaves as before and new unit path
    // changes actual MIX values during live playback, no new command/event errors.
    rtal_stop();rtal_panic();advance(172);rtal_load(6);advance(344);rtal_play();advance(344);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,5,0}));advance(2);rtal_panel_capture(&f);assert(f.running);
    rtal_engine_diag_t before,after;rtal_diag(&before);unsigned livechecks=0;
    for(unsigned k=0;k<4;k++)for(unsigned j=0;j<4;j++){
        int v=atoi(rtal_knob_read(&f,k,0).value),d=v+steps[j]<=100?steps[j]:-steps[j];
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PARAM_STEP,HB_ENC_KNOB1+k,d}));advance(16);rtal_panel_capture(&f);assert(f.running&&atoi(rtal_knob_read(&f,k,0).value)==v+d);
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PARAM_STEP,HB_ENC_KNOB1+k,-d}));advance(16);rtal_panel_capture(&f);assert(f.running&&atoi(rtal_knob_read(&f,k,0).value)==v);livechecks+=2;
    }
    rtal_diag(&after);assert(after.command_errors==before.command_errors&&after.event_errors==before.event_errors);
    puts("LIVE P06 exact MIX values and restore PASS");printf("LIVE checks %u\n",livechecks);
    rtal_stop();rtal_panic();advance(172);pthread_mutex_lock(&m);atomic_store(&quit,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);pthread_join(th,NULL);return 0;
}
/* V0.3C FIX1: five original encoder clicks, not five display units.
 * Check real MIX values including safe clamping and live arrangement edits. */
if(argc>3 && !strcmp(argv[3],"coarse")){
    static rtal_panel_frame_t f;rtal_load(0);advance(344);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,5,0}));advance(2);rtal_panel_capture(&f);
    for(unsigned k=0;k<4;k++){
        int v=atoi(rtal_knob_read(&f,k,0).value),d=v<=75?5:-5;
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_KNOB1+k,d}));advance(2);rtal_panel_capture(&f);assert(atoi(rtal_knob_read(&f,k,0).value)==v+5*d);
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_KNOB1+k,-d}));advance(2);rtal_panel_capture(&f);assert(atoi(rtal_knob_read(&f,k,0).value)==v);
    }
    for(unsigned i=0;i<5;i++){assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_KNOB1,5}));advance(2);}rtal_panel_capture(&f);assert(atoi(rtal_knob_read(&f,0,0).value)==100);
    for(unsigned i=0;i<5;i++){assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_KNOB1,-5}));advance(2);}rtal_panel_capture(&f);assert(atoi(rtal_knob_read(&f,0,0).value)==0);
    rtal_stop();rtal_panic();advance(172);rtal_load(6);advance(344);rtal_play();advance(344);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,5,0}));advance(2);rtal_panel_capture(&f);assert(f.running&&f.setup==6);
    int v=atoi(rtal_knob_read(&f,0,0).value),d=v>=25?-5:5;rtal_engine_diag_t db,da;rtal_diag(&db);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_KNOB1,d}));advance(64);rtal_panel_capture(&f);assert(f.running&&atoi(rtal_knob_read(&f,0,0).value)==v+5*d);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_KNOB1,-d}));advance(64);rtal_panel_capture(&f);assert(f.running&&atoi(rtal_knob_read(&f,0,0).value)==v);rtal_diag(&da);assert(da.command_errors==db.command_errors&&da.event_errors==db.event_errors);
    rtal_stop();rtal_panic();advance(172);pthread_mutex_lock(&m);atomic_store(&quit,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);pthread_join(th,NULL);
    puts("COARSE EDIT PASS: 4 MIX controls +/-5 encoder clicks = +/-25 displayed units, clamp 0/100, P06 running change and restore with no new command/event errors");return 0;
}
if(argc>3 && !strcmp(argv[3],"pccontext")){
    static rtal_panel_frame_t f;unsigned n=0;
    for(unsigned p=0;p<32;p++){
        rtal_stop();rtal_panic();advance(172);rtal_factory_recall(p);advance(344);
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,11,0}));advance(2);rtal_panel_capture(&f);
        assert(f.pc_tag==rtal_pc_context());uint32_t prior=f.pc_tag;
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,0,0}));assert(prior!=rtal_pc_context());advance(2);rtal_panel_capture(&f);
        rtal_knob_ui_t k=rtal_knob_read(&f,0,0);int d=atoi(k.value)>50?-1:1;prior=f.pc_tag;
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PARAM_STEP,HB_ENC_KNOB1,d}));advance(8);rtal_panel_capture(&f);assert(f.pc_tag!=prior);
        uint8_t payload[240];rtal_record_export(payload);assert(rtal_pc_record_valid(payload));payload[0]^=1;assert(!rtal_pc_record_valid(payload));n++;
    }
    rtal_stop();rtal_panic();advance(172);rtal_factory_recall(6);advance(344);rtal_play();advance(344);
    rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,9,0});advance(8);rtal_panel_capture(&f);uint32_t tag=f.pc_tag;unsigned stable=0;
    for(unsigned i=0;i<32;i++){advance(17);rtal_panel_capture(&f);stable+=f.pc_tag==tag;}assert(stable==32);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,1,9}));assert(rtal_pc_context()!=tag);
    rtal_stop();rtal_panic();advance(172);pthread_mutex_lock(&m);atomic_store(&quit,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);pthread_join(th,NULL);
    printf("PC CONTEXT PASS %u setup/page/value changes, record signature checks, 32 stable playing snapshots, sequence cursor change\n",n);return 0;
}
if(argc>3 && !strcmp(argv[3],"panel")){
    static rtal_panel_frame_t f; unsigned max=0, count=0, cards=0, special=0, inactive=0;
    for(unsigned p=0;p<32;p++){
        rtal_stop();rtal_panic();advance(172);assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PRESET,p,0}));advance(344);
        for(unsigned page=0;page<12;page++){
            assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,page,0}));advance(2);rtal_panel_capture(&f);
            assert(f.page==page && f.setup==p && f.count>0 && !f.overflow);
            unsigned texts=0;for(unsigned i=0;i<f.count;i++){if(f.op[i].text){texts++;assert(memchr(f.op[i].s,0,sizeof f.op[i].s));}}
            assert(texts>=8);
            unsigned valid=0;for(unsigned k=0;k<4;k++){rtal_knob_ui_t card=rtal_knob_read(&f,k,0);if(card.valid){assert(card.bar<=100);if(!card.enabled)inactive++;else assert(card.label[0]);valid++;}assert(rtal_knob_read(&f,k,1).valid);}
            assert(valid==4||valid==0);if(valid==4)cards+=4;else{assert(page==8);special++;}
            if(f.count>max)max=f.count;count++;
        }
    }
    assert(!rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,12,0}));assert(!rtal_panel_apply((rtal_panel_event_t){RTAL_KEY,27,100}));assert(!rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,7,1}));
    rtal_load(0);advance(344);rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,1,0});advance(2);
    rtal_engine_diag_t db,da;rtal_diag(&db);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_KEY,10,100}));advance(100);rtal_resource_t r;rtal_resource(&r);assert(r.owned[1]>0);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_RELEASE,0,0}));advance(172);rtal_resource(&r);assert(r.owned[1]==0);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_KNOB1,1}));advance(16);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_KNOB2|128,1}));advance(16);rtal_panel_capture(&f);assert(f.page==1);
    rtal_diag(&da);assert(da.command_errors==db.command_errors&&da.event_errors==db.event_errors);
    /* Verify visible parameter values, not just event acceptance. */
    rtal_load(0);advance(344);assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,5,0}));advance(2);rtal_panel_capture(&f);
    for(unsigned k=0;k<4;k++){
        rtal_knob_ui_t before=rtal_knob_read(&f,k,0);assert(before.valid);int initial=atoi(before.value);int dir=initial<=95?1:-1;
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_KNOB1+k,dir}));advance(2);rtal_panel_capture(&f);
        assert(atoi(rtal_knob_read(&f,k,0).value)==initial+5*dir);
        assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_KNOB1+k,-dir}));advance(2);rtal_panel_capture(&f);
        assert(atoi(rtal_knob_read(&f,k,0).value)==initial);
    }
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,11,0}));advance(2);rtal_panel_capture(&f);
    unsigned fx=f.fx_cut;int dir=fx<=975?1:-1;assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_KNOB1|128,dir}));advance(2);rtal_panel_capture(&f);assert(f.fx_cut==fx+15*dir&&f.page==11);
    /* The same edit path while the heaviest factory arrangement runs. */
    rtal_stop();rtal_panic();advance(172);rtal_load(6);advance(344);rtal_play();advance(344);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,5,0}));advance(2);rtal_panel_capture(&f);assert(f.running&&f.setup==6);
    rtal_diag(&db);int live_value=atoi(rtal_knob_read(&f,0,0).value);dir=live_value<=95?1:-1;
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_KNOB1,dir}));advance(64);rtal_panel_capture(&f);assert(f.running&&atoi(rtal_knob_read(&f,0,0).value)==live_value+5*dir);
    assert(rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,HB_ENC_KNOB1,-dir}));advance(64);rtal_panel_capture(&f);assert(f.running&&atoi(rtal_knob_read(&f,0,0).value)==live_value);rtal_diag(&da);assert(da.command_errors==db.command_errors&&da.event_errors==db.event_errors);
    rtal_stop();rtal_panic();advance(172);puts("LIVE EDIT PASS P06 BAND: MIX level changed and restored, arrangement still running, zero new command/event errors");
    printf("PRECISION EDIT PASS cards=%u inactive=%u special_pages=%u MIX all four +/- exact 5-unit changes; FX cutoff exact 15 units\n",cards,inactive,special);
    printf("PANEL PASS %u setup/page snapshots, max ops %u, invalid event checks, key/release and FX encoder routing\n",count,max);
    pthread_mutex_lock(&m);atomic_store(&quit,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);pthread_join(th,NULL);return 0;
}

for(unsigned p=0;p<32;p++)for(unsigned mode=0;mode<3;mode++){
rtal_stop();rtal_panic();advance(172);if(argc>3&&!strcmp(argv[3],"factorybench"))rtal_factory_recall(p);else rtal_load(p);rtal_engine_diag_t d,b;advance(172);rtal_diag(&d);unsigned age=172;while(d.pending&&age<1720){advance(1);rtal_diag(&d);age++;}assert(rtal_current_setup()==p);if(d.pending){printf("TIMEOUT setup %u\n",p);fail++;continue;}
rtal_diag(&b);rtal_resource_t rb,ra;rtal_resource(&rb);if(mode)rtal_benchmark_play(mode);if(mode!=1){orrery_module.note(0,60,100);orrery_module.note(0,64,100);orrery_module.note(0,67,100);orrery_module.note(0,72,100);}advance(172);rtal_diag(&d);age=172;while(d.running!=(mode!=0)&&age<1720){advance(1);rtal_diag(&d);age++;}peak=stereo=0;advance(measured);rtal_diag(&d);rtal_resource(&ra);
int ok=(d.running==(mode!=0))&&(peak>=32||(p==31&&mode==1))&&d.parallel_blocks>b.parallel_blocks&&!d.parallel_failed&&d.parallel_fallbacks==b.parallel_fallbacks&&d.parallel_inline==b.parallel_inline&&d.rejected==b.rejected&&d.rejected_notes==b.rejected_notes&&d.release_refused==b.release_refused&&d.command_errors==b.command_errors&&d.event_errors==b.event_errors&&d.seq_faults==b.seq_faults&&d.seq_dropped==b.seq_dropped&&d.seq_base_errors==b.seq_base_errors&&d.backend_errors==b.backend_errors&&d.clipped==b.clipped&&d.clamped==b.clamped;
printf("P%02u %-18s MODE=%u %s PEAK=%d STEREO=%d PAR=%u FALLBACK=%u CMD_ERR=%u EVT_ERR=%u REL_REF=%u SEQ_FAULT=%u SEQ_DROP=%u SEQ_BASE=%u BACKEND=%u CLIP=%u CLAMP=%u RUN=%u LAST_ERR=%d NOTE_REJECT=%u\n",p,rtal_setup_name(p),mode,ok?"PASS":"FAIL",peak,stereo,d.parallel_blocks-b.parallel_blocks,d.parallel_fallbacks-b.parallel_fallbacks,d.command_errors-b.command_errors,d.event_errors-b.event_errors,d.release_refused-b.release_refused,d.seq_faults-b.seq_faults,d.seq_dropped-b.seq_dropped,d.seq_base_errors-b.seq_base_errors,d.backend_errors-b.backend_errors,d.clipped-b.clipped,d.clamped-b.clamped,d.running,d.last_error,d.rejected_notes-b.rejected_notes);printf("RESOURCE P%02u MODE=%u CAP=%u RESERVE=%u DENIED=%u RECLAIMED=%u\n",p,mode,ra.cap[1],ra.reserve,ra.denied-rb.denied,ra.reclaimed-rb.reclaimed);if(ok)pass++;else fail++;
}
if(!original){
    /* Hold two live pitches while stopped, then start a lead phrase. Verify
     * sequencer priority on an already full lead and stale releases. */
    rtal_stop();rtal_panic();advance(172);rtal_load(4);advance(344);
    rtal_resource_t before, after;rtal_engine_diag_t db,da;rtal_resource(&before);rtal_diag(&db);
    orrery_module.note(0,60,100);orrery_module.note(0,61,100);advance(4);
    rtal_resource(&after);assert(after.voices[1]==2);
    rtal_play();advance(1024);rtal_resource(&after);rtal_diag(&da);
    assert(after.reclaimed>before.reclaimed);assert(da.event_errors==db.event_errors && da.command_errors==db.command_errors);
    orrery_module.note(0,60,0);orrery_module.note(0,61,0);advance(4);
    rtal_live_release();orrery_module.note(0,64,100);advance(172);rtal_diag(&da);assert(da.running);
    puts("LIVE RELEASE PASS: retrigger while band remains running");
    rtal_stop();rtal_panic();advance(172);rtal_resource(&after);rtal_diag(&da);
    assert(after.voices[1]==0 && after.owned[1]==0);assert(da.command_errors==db.command_errors && da.event_errors==db.event_errors);
    puts("TRANSITION PASS: full live lead -> PLAY -> reclaim -> stale note-offs -> STOP, zero lead owners");
}
rtal_stop();rtal_panic();advance(172);pthread_mutex_lock(&m);atomic_store(&quit,1);pthread_cond_signal(&cv);pthread_mutex_unlock(&m);pthread_join(th,NULL);printf("NATIVE PANEL SNAPSHOTS=%u OVERFLOW=0\n",captured);printf("NATIVE SUMMARY PASS=%u FAIL=%u\n",pass,fail);return fail?1:0;}
