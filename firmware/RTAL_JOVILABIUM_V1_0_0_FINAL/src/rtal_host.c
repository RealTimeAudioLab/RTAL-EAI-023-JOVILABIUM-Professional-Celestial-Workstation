/* SPDX-License-Identifier: GPL-3.0-only
 * RTAL JOVILABIUM V0.3B FIX6: touch and benchmark host for the original ORRERY engine.
 * Original DSP is called only by core 1, except its own dispatched worker jobs.
 */
#include "rtal_host.h"
#include "../ProductIdentity.h"
#include "../BoardConfig.h"
#include "orrery_bridge.h"
#include "rtal_pcm.h"
#include "rtal_library.h"
#include "rtal_pc_protocol.h"
#include "rtal_snapshot_policy.h"
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "driver/i2s_std.h"
#include "esp_cpu.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#define FS 44100u
#define FRAMES 256u
#define BUDGET_US 5804u
#define BCLK 16
#define WS 15
#define DOUT 7
#define WARM 172u
#define SETTLE 172u
#define MEASURE 512u
#define CMD_SIZE 96
#define MIDI_RX_CAPACITY 128u
static QueueHandle_t commands, reports, midi_rx, midi_tx;
static atomic_uint midi_config=JOVI_MIDI_DEFAULT, midi_armed, midi_idle, midi_drop, midi_overflow, midi_tx_drop;
static atomic_uint midi_prefilter[2],midi_bench_filter,midi_bench_gate,midi_queue_peak,midi_boot_gate,midi_boot_filter;
static unsigned midi_recoveries,midi_service_max,midi_pc_coalesced;
static unsigned midi_received[2],midi_ignored,midi_failed,midi_clocks,midi_lost,midi_bpm,midi_tx_count,midi_age_max;
static jovi_clock ext_clock;
static uint32_t clock_deadline, last_tick;
static unsigned tx_running, clock_wait, transport_paused;
static uint8_t midi_bank[2];
static atomic_uint learn_map[5]={JOVI_LEARN_EMPTY,JOVI_LEARN_EMPTY,JOVI_LEARN_EMPTY,JOVI_LEARN_EMPTY,JOVI_LEARN_EMPTY},learn_revision;
unsigned rtal_host_learn_get(unsigned p){return p<5?atomic_load(&learn_map[p]):JOVI_LEARN_EMPTY;}
static int learn_match(unsigned port,unsigned ch,unsigned cc){
    if(cc>=120||cc==32)return -1;unsigned code=jovi_learn_code(port,ch,cc);
    for(unsigned p=0;p<5;p++)if(rtal_host_learn_get(p)==code)return p;return -1;
}
uint64_t rtal_host_learn_pack(void){
    for(unsigned retry=0;retry<3;retry++){unsigned rev=atomic_load(&learn_revision);if(rev&1u)continue;uint64_t v=0;
        for(unsigned p=0;p<5;p++)v|=(uint64_t)rtal_host_learn_get(p)<<(12*p);
        if(rev==atomic_load(&learn_revision))return v;
    }return UINT64_MAX;
}
static void learn_assign(unsigned p,unsigned code){
    if(p>=5||!jovi_learn_valid(code))return;atomic_fetch_add(&learn_revision,1);
    if(code!=JOVI_LEARN_EMPTY)for(unsigned q=0;q<5;q++)if(q!=p&&rtal_host_learn_get(q)==code)atomic_store(&learn_map[q],JOVI_LEARN_EMPTY);
    atomic_store(&learn_map[p],code);atomic_fetch_add(&learn_revision,1);
}
int rtal_host_learn_restore(uint64_t pack){
    if(!jovi_learn_pack_valid(pack))return 0;
    atomic_fetch_add(&learn_revision,1);for(unsigned p=0;p<5;p++)atomic_store(&learn_map[p],(unsigned)(pack>>(12*p))&4095u);atomic_fetch_add(&learn_revision,1);
    uint32_t c=rtal_host_midi_config();atomic_store(&midi_config,jovi_learn_mirror(c,rtal_host_learn_get(jovi_target(c))));return 1;
}
void rtal_host_midi_init(uint32_t c){
    if(!jovi_config_valid(c))c=JOVI_MIDI_DEFAULT;if(jovi_cc(c)==32)c=jovi_field(c,9,127,127);if(!RTAL_USB_MIDI&&jovi_clock_mode(c)==JOVI_EXT_USB)c=jovi_field(c,4,3,JOVI_INT);
    for(unsigned p=0;p<5;p++)atomic_store(&learn_map[p],JOVI_LEARN_EMPTY);
    if(jovi_cc(c)<120)learn_assign(jovi_target(c),jovi_learn_code(jovi_learn_port(c),jovi_learn_ch(c),jovi_cc(c)));
    atomic_store(&midi_config,jovi_learn_mirror(c,rtal_host_learn_get(jovi_target(c))));
}
uint32_t rtal_host_midi_config(void){return atomic_load(&midi_config);}
unsigned rtal_host_midi_armed(void){return atomic_load(&midi_armed);}
unsigned rtal_host_midi_idle(void){return atomic_load(&midi_idle);}
void rtal_host_midi_overflow(void){atomic_fetch_add(&midi_drop,1);atomic_store(&midi_overflow,1);}
int rtal_host_midi_rx(jovi_midi_msg m){
    if(m.port>1)return 0;
    if(atomic_load(&midi_boot_gate)){atomic_fetch_add(&midi_boot_filter,1);return 1;}
    if(atomic_load(&midi_bench_gate)){atomic_fetch_add(&midi_bench_filter,1);return 1;}
    uint32_t c=rtal_host_midi_config();unsigned type=m.st&0xf0u,ch=m.st&15u;
    /* The audio-owner dispatcher still validates everything. Drop only
     * known irrelevant messages before they occupy the realtime queue. */
    int ignore=0;
    if(m.st>=0xf8)ignore=m.st!=0xff && jovi_clock_mode(c)!=m.port+1;
    else if(jovi_part(c,ch)<0)ignore=!(type==0xb0 && (atomic_load(&midi_armed)||learn_match(m.port,ch,m.a)>=0));
    else if(type==0xa0||type==0xd0)ignore=1;
    if(ignore){atomic_fetch_add(&midi_prefilter[m.port],1);return 1;}
    if(midi_rx&&xQueueSend(midi_rx,&m,0)==pdTRUE){unsigned n=uxQueueMessagesWaiting(midi_rx);if(n>atomic_load(&midi_queue_peak))atomic_store(&midi_queue_peak,n);return 1;}
    rtal_host_midi_overflow();return 0;
}
int rtal_host_midi_tx(uint8_t *s){return midi_tx&&xQueueReceive(midi_tx,s,0)==pdTRUE;}
static void midi_emit(uint8_t st){if(xQueueSend(midi_tx,&st,0)!=pdTRUE)atomic_fetch_add(&midi_tx_drop,1);else midi_tx_count++;}

static SemaphoreHandle_t panel_lock;
static rtal_panel_frame_t *panel;
static uint32_t panel_seq,panel_skip,panel_overflow;
static uint32_t panel_last,panel_defer,panel_forced,panel_capture_max;
static TaskHandle_t worker;
static i2s_chan_handle_t tx;
static atomic_bool job_out;
static void (*job_fn)(uint32_t);
static uint32_t job_arg;
static atomic_uint report_drop, command_drop;
static uint32_t jobs, wait_max, wait_count;
static uint64_t wait_sum;
static int32_t mix[FRAMES*2];
static int32_t pcm[FRAMES*2];
static uint32_t volume=70;
static uint32_t blocks;
static int64_t previous_start;
static unsigned warm;
static const uint8_t chord[4]={60,64,67,72};
// Audio-owner scoped TFT report suppression; explicit CDC requests are unchanged.
static bool panel_report_suppressed;
static void report(const char *fmt,...) {
    if(!RTAL_SERIAL_LOGS && panel_report_suppressed)return;
    char line[RTAL_REPORT_SIZE]={0}; va_list ap; va_start(ap,fmt); vsnprintf(line,sizeof line,fmt,ap); va_end(ap);
    if(!reports || xQueueSend(reports,line,0)!=pdTRUE) atomic_fetch_add(&report_drop,1);
}
static void job_loop(void *unused) {
    (void)unused;
    for(;;) { ulTaskNotifyTake(pdTRUE,portMAX_DELAY); if(!atomic_load_explicit(&job_out,memory_order_acquire)) continue;
        job_fn(job_arg); atomic_store_explicit(&job_out,false,memory_order_release); }
}
static int job_run(void (*fn)(uint32_t),uint32_t a) {
    if(!worker || atomic_load_explicit(&job_out,memory_order_acquire)) return 0;
    job_fn=fn; job_arg=a; atomic_store_explicit(&job_out,true,memory_order_release); xTaskNotifyGive(worker); jobs++; return 1;
}
static int job_wait(void) { uint32_t t=esp_cpu_get_cycle_count(); while(atomic_load_explicit(&job_out,memory_order_acquire)) {} uint32_t d=esp_cpu_get_cycle_count()-t; if(d>wait_max)wait_max=d; wait_sum+=d; wait_count++; return 0; }
static uint32_t h_ms(void){return (uint32_t)(esp_timer_get_time()/1000);}
static uint32_t h_ticks(void){return esp_cpu_get_cycle_count();}
static void h_log(const char *s){if(RTAL_SERIAL_LOGS)report("ENGINE %s",s);}
static void h_log_u32(const char *s,uint32_t v){if(RTAL_SERIAL_LOGS)report("ENGINE %s %lu",s,(unsigned long)v);}
static void h_fill(int32_t x,int32_t y,int32_t w,int32_t h,uint16_t c){rtal_panel_fill(x,y,w,h,c);}
static void h_text(int32_t x,int32_t y,int32_t w,uint32_t b,const char*s,uint16_t c,uint32_t center){rtal_panel_text(x,y,w,b,s,c,center);}
static void h_led(uint32_t a,uint32_t b){rtal_panel_led(a,b);}
static void h_base(uint32_t n){(void)n;}
/* Intentionally volatile factory-only session; no flash writes during audio. */
static int h_load(void *p,uint32_t n){(void)p;(void)n;return 1;}
static void h_save(const void*p,uint32_t n){(void)p;(void)n;}
static int h_bl(uint32_t i,void*p,uint32_t n){(void)i;(void)p;(void)n;return -1;}
static int h_bs(uint32_t i,const void*p,uint32_t n){(void)i;(void)p;(void)n;return -1;}
static const hb_host_t HOST={.abi=HB_ABI,.size=sizeof(hb_host_t),.board=HB_BOARD_FM1,.ms=h_ms,.ticks=h_ticks,.log=h_log,.log_u32=h_log_u32,.fill=h_fill,.text=h_text,.led=h_led,.rand=esp_random,.load=h_load,.save=h_save,.bank_load_n=h_bl,.bank_save_n=h_bs,.c1_run=job_run,.c1_wait=job_wait,.key_base=h_base};
typedef struct {uint32_t n, dsp_max, work_max, draw_max, late, gap, write_err, short_write, peak_l, peak_r, stereo, host_clip; uint64_t dsp_sum,work_sum,draw_sum;uint32_t late_dsp,late_snapshot,peak_dsp_at_work,peak_draw_at_work,peak_capture_at_work;} Stats;
static Stats live, test;
static void acc(Stats *s,uint32_t dsp,uint32_t work,uint32_t draw,uint32_t gap,uint32_t err,uint32_t shortw,uint32_t pl,uint32_t pr,uint32_t stereo,uint32_t clip,uint32_t capture_us){
    s->n++; s->dsp_sum+=dsp;s->work_sum+=work;s->draw_sum+=draw;
    if(dsp>s->dsp_max)s->dsp_max=dsp;if(work>s->work_max){s->work_max=work;s->peak_dsp_at_work=dsp;s->peak_draw_at_work=draw;s->peak_capture_at_work=capture_us;}if(draw>s->draw_max)s->draw_max=draw;
    s->late+=work>BUDGET_US; s->late_dsp+=(work>BUDGET_US && dsp>BUDGET_US);s->late_snapshot+=(work>BUDGET_US && capture_us!=0);s->gap+=gap;s->write_err+=err;s->short_write+=shortw;
    if(pl>s->peak_l)s->peak_l=pl;if(pr>s->peak_r)s->peak_r=pr;s->stereo+=stereo;s->host_clip+=clip;
}
static void stats_line(const char*label,const Stats*s){
    report("%s BLOCKS=%lu DSP_AVG=%lu DSP_MAX=%lu WORK_AVG=%lu WORK_MAX=%lu DRAW_AVG=%lu DRAW_MAX=%lu LATE=%lu GAP=%lu WRITE_ERR=%lu SHORT=%lu PEAK_L=%lu PEAK_R=%lu STEREO_BLOCKS=%lu HOST_CLIP=%lu LATE_DSP=%lu LATE_WITH_SNAPSHOT=%lu PEAK_WORK_DSP=%lu PEAK_WORK_DRAW=%lu PEAK_WORK_CAPTURE=%lu",label,(unsigned long)s->n,(unsigned long)(s->n?s->dsp_sum/s->n:0),(unsigned long)s->dsp_max,(unsigned long)(s->n?s->work_sum/s->n:0),(unsigned long)s->work_max,(unsigned long)(s->n?s->draw_sum/s->n:0),(unsigned long)s->draw_max,(unsigned long)s->late,(unsigned long)s->gap,(unsigned long)s->write_err,(unsigned long)s->short_write,(unsigned long)s->peak_l,(unsigned long)s->peak_r,(unsigned long)s->stereo,(unsigned long)s->host_clip,(unsigned long)s->late_dsp,(unsigned long)s->late_snapshot,(unsigned long)s->peak_dsp_at_work,(unsigned long)s->peak_draw_at_work,(unsigned long)s->peak_capture_at_work);
}
static void resource_line(void){
    rtal_resource_t r;rtal_resource(&r);
    report("RESOURCE MODE=%s RESERVE=%u DENIED=%u RECLAIMED=%u WORKER_MASK=%02x WAIT_AVG_CYCLES=%u WAIT_MAX_CYCLES=%u",r.enabled?"AUTO":"ORIGINAL",(unsigned)r.reserve,(unsigned)r.denied,(unsigned)r.reclaimed,(unsigned)r.mask,(unsigned)(wait_count?wait_sum/wait_count:0),(unsigned)wait_max);
    report("TRACK BASS=%u/%u LEAD=%u/%u STR=%u/%u DRUM=%u/%u FX=%u/%u OWNED=%u,%u,%u,%u,%u COST_CYCLES=%u,%u,%u,%u,%u",(unsigned)r.voices[0],(unsigned)r.cap[0],(unsigned)r.voices[1],(unsigned)r.cap[1],(unsigned)r.voices[2],(unsigned)r.cap[2],(unsigned)r.voices[3],(unsigned)r.cap[3],(unsigned)r.voices[4],(unsigned)r.cap[4],(unsigned)r.owned[0],(unsigned)r.owned[1],(unsigned)r.owned[2],(unsigned)r.owned[3],(unsigned)r.owned[4],(unsigned)r.cost[0],(unsigned)r.cost[1],(unsigned)r.cost[2],(unsigned)r.cost[3],(unsigned)r.cost[4]);
}
static void diag(void){
    report("LIB SESSION ID=%u ONLINE=%u USERS=%u BUSY=%u STATUS=%u",jovi_lib_selected(),jovi_lib_online(),jovi_lib_count(),jovi_lib_busy(),jovi_lib_status());
    report("MEMORY FX_BANK_MIDI_PSRAM=%u FX_INTERNAL=%u REVERB=%s READY=%d",(unsigned)rtal_memory_psram_bytes(),(unsigned)rtal_memory_internal_bytes(),rtal_memory_internal_bytes()?"INTERNAL":"PSRAM",rtal_memory_ready());
    resource_line();
    report("PANEL SNAPSHOTS=%u SKIP=%u OVERFLOW=%u DEFER=%u FORCED=%u CAPTURE_MAX_US=%u",(unsigned)panel_seq,(unsigned)panel_skip,(unsigned)panel_overflow,(unsigned)panel_defer,(unsigned)panel_forced,(unsigned)panel_capture_max);
    rtal_engine_diag_t d;rtal_diag(&d);stats_line("DIAG",&live);
    report("ENGINE P%02u %s RUN=%lu PENDING=%08lx JOBS=%lu PAR=%lu INLINE=%lu FALLBACK=%lu PAR_FAIL=%lu REJECT=%lu RELEASE_REFUSED=%lu CMD_ERR=%lu EVT_ERR=%lu SEQ_FAULT=%lu SEQ_DROP=%lu SEQ_BASE=%lu NOTE_REJECT=%lu BACKEND=%lu OWNED=%lu MIX_CLIP=%lu MIX_CLAMP=%lu LAST_ERR=%ld",rtal_current_setup(),rtal_setup_name(rtal_current_setup()),(unsigned long)d.running,(unsigned long)d.pending,(unsigned long)jobs,(unsigned long)d.parallel_blocks,(unsigned long)d.parallel_inline,(unsigned long)d.parallel_fallbacks,(unsigned long)d.parallel_failed,(unsigned long)d.rejected,(unsigned long)d.release_refused,(unsigned long)d.command_errors,(unsigned long)d.event_errors,(unsigned long)d.seq_faults,(unsigned long)d.seq_dropped,(unsigned long)d.seq_base_errors,(unsigned long)d.rejected_notes,(unsigned long)d.backend_errors,(unsigned long)d.owned_notes,(unsigned long)d.clipped,(unsigned long)d.clamped,(long)d.last_error);
    report("RAM INTERNAL=%u LARGEST=%u PSRAM=%u AUDIO_STACK_FREE=%u WORKER_STACK_FREE=%u REPORT_DROP=%u CMD_DROP=%u RESET_REASON=%d",(unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),(unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),(unsigned)uxTaskGetStackHighWaterMark(NULL),(unsigned)uxTaskGetStackHighWaterMark(worker),atomic_load(&report_drop),atomic_load(&command_drop),(int)esp_reset_reason());
}
/* Cases: 0 = solo four-note chord, 1 = band only, 2 = band + chord. */
static struct {unsigned active, p, mode, last_p, last_mode, phase, age, count, pass, fail, nmeasure; uint32_t drop0, cmd0; rtal_engine_diag_t before; rtal_resource_t resource_before;} bench;
static void chord_on(void){ for(unsigned i=0;i<4;i++) orrery_module.note(0,chord[i],100); }
static void silence(void){rtal_panel_apply((rtal_panel_event_t){RTAL_RELEASE,0,0});rtal_stop();rtal_panic();}
/* Selection and transaction requests are handled exclusively by the audio
 * owner. SD loop sees only a sealed mailbox copy, never live engine state. */
static unsigned active_id,lib_lock_reject,lib_load_count,lib_load_refused;
/* Audio-owner recall generation. Same-slot recall invalidates old PC gestures. */
static uint32_t pc_epoch=1,pc_mix_ok,pc_mix_refused,pc_edit_ok,pc_edit_refused;
static void pc_new_epoch(void){if(++pc_epoch==0)pc_epoch=1;}
static unsigned seq_accepted,seq_refused;
static uint8_t bench_record[JOVI_RECORD_BYTES];
static unsigned bench_mute,bench_solo,bench_volume;
static unsigned bench_id;
/* Validation is owned by the audio task. No SD writes or new task/queue.
 * All timing verdicts retain the existing strict benchmark criterion. */
static struct {
    unsigned active, stage, plan, cases, pass, fail, late_cases, late_blocks;
    unsigned blocks, work_max, pre_ok, cache_slots, cache_used, cache_bad, cache_online;
    unsigned restore_ok, restore_import, outcome, start_internal, start_psram;
    uint32_t started, drops, cmds, panel_overflows;
    Stats live_before;rtal_engine_diag_t engine_before;
} validation;
static void validation_status(void){
    report("VALIDATE STATUS ACTIVE=%u STAGE=%u PLAN=%u CASES=%u PASS=%u FAIL=%u LATE_CASES=%u LATE_BLOCKS=%u BLOCKS=%u OUTCOME=%u",validation.active,validation.stage,validation.plan,validation.cases,validation.pass,validation.fail,validation.late_cases,validation.late_blocks,validation.blocks,validation.outcome);
}
static unsigned validation_ram(void){return (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);}
static unsigned validation_psram(void){return (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM);}
static void validation_finish(unsigned aborted){
    unsigned rd=atomic_load(&report_drop)-validation.drops,cd=atomic_load(&command_drop)-validation.cmds,po=panel_overflow-validation.panel_overflows;
    rtal_engine_diag_t after;rtal_diag(&after);const rtal_engine_diag_t *b=&validation.engine_before;
    unsigned engine_ok=after.rejected==b->rejected&&after.release_refused==b->release_refused&&after.command_errors==b->command_errors&&after.event_errors==b->event_errors&&after.parallel_inline==b->parallel_inline&&after.parallel_fallbacks==b->parallel_fallbacks&&after.parallel_failed==b->parallel_failed&&after.seq_faults==b->seq_faults&&after.seq_dropped==b->seq_dropped&&after.seq_base_errors==b->seq_base_errors&&after.rejected_notes==b->rejected_notes&&after.backend_errors==b->backend_errors&&after.clipped==b->clipped&&after.clamped==b->clamped;
    const Stats *l=&validation.live_before;
    unsigned audio_ok=live.gap==l->gap&&live.write_err==l->write_err&&live.short_write==l->short_write&&live.host_clip==l->host_clip;
    validation.active=0;
    validation.outcome=aborted?3:(engine_ok&&audio_ok&&!validation.fail&&validation.pre_ok&&validation.restore_ok&&validation.cache_slots==JOVI_USERS&&!validation.cache_bad&&!rd&&!cd&&!po&&validation.cases==(validation.plan==3?192u:96u)?1:2);
    report("VALIDATE SYSTEM AUDIO_OK=%u ENGINE_OK=%u LATE_ALL=%u GAP=%u WRITE_ERR=%u SHORT=%u HOST_CLIP=%u CMD_ERR=%u EVT_ERR=%u REJECT=%u NOTE_REJECT=%u SEQ_FAULT=%u SEQ_DROP=%u SEQ_BASE=%u BACKEND=%u PAR_FAIL=%u FALLBACK=%u INLINE=%u REL_REF=%u MIX_CLIP=%u MIX_CLAMP=%u",audio_ok,engine_ok,live.late-l->late,live.gap-l->gap,live.write_err-l->write_err,live.short_write-l->short_write,live.host_clip-l->host_clip,after.command_errors-b->command_errors,after.event_errors-b->event_errors,after.rejected-b->rejected,after.rejected_notes-b->rejected_notes,after.seq_faults-b->seq_faults,after.seq_dropped-b->seq_dropped,after.seq_base_errors-b->seq_base_errors,after.backend_errors-b->backend_errors,after.parallel_failed-b->parallel_failed,after.parallel_fallbacks-b->parallel_fallbacks,after.parallel_inline-b->parallel_inline,after.release_refused-b->release_refused,after.clipped-b->clipped,after.clamped-b->clamped);
    report("VALIDATE MEMORY INTERNAL_BEFORE=%u INTERNAL_AFTER=%u PSRAM_BEFORE=%u PSRAM_AFTER=%u LARGEST=%u AUDIO_STACK=%u WORKER_STACK=%u",validation.start_internal,validation_ram(),validation.start_psram,validation_psram(),(unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),(unsigned)uxTaskGetStackHighWaterMark(NULL),(unsigned)uxTaskGetStackHighWaterMark(worker));
    report("VALIDATE SUMMARY %s CASES=%u PASS=%u FAIL=%u BLOCKS=%u LATE_CASES=%u LATE_BLOCKS=%u WORK_MAX=%u PREFLIGHT=%u CACHE_ONLINE=%u CACHE_CHECKED=%u CACHE_BAD=%u RESTORE=%u REPORT_DROP=%u CMD_DROP=%u PANEL_OVERFLOW=%u ELAPSED_MS=%lu",validation.outcome==1?"PASS":aborted?"ABORT":"FAIL",validation.cases,validation.pass,validation.fail,validation.blocks,validation.late_cases,validation.late_blocks,validation.work_max,validation.pre_ok,validation.cache_online,validation.cache_used,validation.cache_bad,validation.restore_ok,rd,cd,po,(unsigned long)(h_ms()-validation.started));
    report("VALIDATE EXTERNAL PENDING DIN USB CLOCK TOUCH SD_WRITE NVS_REBOOT PC_CDC LISTENING; no external certification");
}
/* Pure codec checks using local data, never real MIDI outputs or user writes. */
static unsigned validation_preflight(void){
    jovi_midi_parser parser={0};jovi_midi_msg msg={0};jovi_clock clock={0};unsigned bpm=0;
    unsigned din=!jovi_midi_byte(&parser,0x90,0,&msg)&&!jovi_midi_byte(&parser,60,1,&msg)&&jovi_midi_byte(&parser,100,2,&msg)&&msg.st==0x90&&msg.a==60&&msg.b==100;
    din=din&&jovi_midi_byte(&parser,0xf8,3,&msg)&&msg.st==0xf8&&!jovi_midi_byte(&parser,61,4,&msg)&&jovi_midi_byte(&parser,0,5,&msg)&&msg.a==61&&msg.b==0;
    unsigned usb=jovi_midi_packet(9,0x91,64,100,0,&msg)&&msg.port==JOVI_USB&&msg.st==0x91&&msg.a==64&&msg.b==100&&!jovi_midi_packet(8,0x91,64,100,0,&msg);
    for(unsigned i=0;i<13;i++)bpm=jovi_clock_pulse(&clock,i*20833u);
    unsigned crc=jovi_crc("123456789",9)==0xcbf43926u;
    unsigned config=jovi_config_valid(rtal_host_midi_config())&&jovi_learn_pack_valid(rtal_host_learn_pack());
    unsigned record=rtal_pc_record_valid(bench_record),memory=rtal_memory_ready();
    report("VALIDATE PREFLIGHT DIN_CODEC=%u USB_CODEC=%u CLOCK_120=%u CRC32=%u CONFIG=%u RECORD=%u MEMORY=%u",din,usb,bpm==120,crc,config,record,memory);
    return din&&usb&&bpm==120&&crc&&config&&record&&memory;
}

static int library_load(unsigned id,int live_change){
    if(id>=JOVI_TOTAL||jovi_lib_busy()){lib_load_refused++;jovi_lib_feedback(4);if(!live_change)report("LIB BUSY/INVALID");return 0;}
    const jovi_record*r=id>=JOVI_FACTORY?jovi_lib_get(id-JOVI_FACTORY):NULL;
    if(id>=JOVI_FACTORY&&!r){lib_load_refused++;jovi_lib_feedback(4);if(!live_change)report("LIB EMPTY U%03u",id-JOVI_FACTORY);return 0;}
    unsigned run=rtal_library_running();
    if(id<JOVI_FACTORY)rtal_factory_recall(id);
    else if(!rtal_record_import(r->data)){lib_load_refused++;jovi_lib_feedback(4);if(!live_change)report("LIB INVALID U%03u",id-JOVI_FACTORY);return 0;}
    active_id=id;pc_new_epoch();jovi_lib_select(id);jovi_lib_feedback(5);
    if(live_change&&run)rtal_library_restart();
    else {clock_wait=0;transport_paused=0;}
    lib_load_count++;if(!live_change)report(id<JOVI_FACTORY?"LIB LOAD P%02u %s":"LIB LOAD U%03u %s",id<JOVI_FACTORY?id:id-JOVI_FACTORY,id<JOVI_FACTORY?rtal_setup_name(id):r->name);return 1;
}
static void lib_name_copy(char *out,const char *in){memset(out,0,24);for(unsigned i=0;i<23&&in[i];i++)out[i]=in[i];}
static void library_write(unsigned op,unsigned slot,unsigned source,const char *name,int overwrite){
    if(slot>=128||!jovi_lib_online()||jovi_lib_busy()||!rtal_midi_quiet()||bench.active){jovi_lib_feedback(4);report("LIB WRITE REFUSED: STOP / RELEASE / SD READY");return;}
    const jovi_record*old=jovi_lib_get(slot);jovi_record r={0};unsigned activate=0;
    if(op==0){ /* save current state */
        if(old&&!overwrite){jovi_lib_feedback(4);report("LIB EXISTS U%03u; use explicit SAVE",slot);return;}
        r.present=1;rtal_record_export(r.data);
        if(name&&*name)lib_name_copy(r.name,name);else if(old)lib_name_copy(r.name,old->name);
        else if(active_id>=JOVI_FACTORY&&jovi_lib_get(active_id-JOVI_FACTORY))lib_name_copy(r.name,jovi_lib_get(active_id-JOVI_FACTORY)->name);
        else lib_name_copy(r.name,rtal_setup_name(rtal_current_setup()));
        activate=1;
    }else if(op==1){const jovi_record*from=jovi_lib_get(source);if(!from||old||slot==source){jovi_lib_feedback(4);report("LIB COPY requires occupied source and empty target");return;}r=*from;}
    else if(op==2){if(!old||!name||!*name){jovi_lib_feedback(4);report("LIB RENAME requires occupied slot and name");return;}r=*old;lib_name_copy(r.name,name);}
    else if(op==3){if(!old||active_id==JOVI_FACTORY+slot){jovi_lib_feedback(4);report("LIB DELETE requires occupied inactive slot");return;}r.present=0;}
    else return;
    if(jovi_lib_submit(slot,&r,activate))report("LIB WRITE PENDING U%03u",slot);else {jovi_lib_feedback(4);report("LIB WRITE INVALID");}
}
static void library_commit(void){unsigned slot,activate;int result=jovi_lib_commit(&slot,&activate);if(!result)return;if(result>0&&activate){active_id=slot+JOVI_FACTORY;pc_new_epoch();jovi_lib_select(active_id);}if(RTAL_SERIAL_LOGS)report("LIB %s U%03u",result>0?"SAVED":"SAVE ERROR",slot);}
static void library_next(int dir){if(!dir)return;unsigned lo=active_id<JOVI_FACTORY?0:JOVI_FACTORY,n=lo?128:JOVI_FACTORY;for(unsigned i=1;i<n;i++){unsigned p=lo+(unsigned)(((int)(active_id-lo)+(dir<0?-(int)i:(int)i)+(int)n)%(int)n);if(p<JOVI_FACTORY||jovi_lib_get(p-JOVI_FACTORY)){library_load(p,1);return;}}}
/* Audio-owner only. MIDI source selection and learning do not alter the GUI's
 * local encoder/page state. A config change releases external ownership. */
static void midi_settings(unsigned id,int value){
    uint32_t c=rtal_host_midi_config(),old=c;
    switch(id){
    case 0: if(value<1||value>12)return;c=jovi_field(c,0,15,value-1);break;
    case 1: if(value<0||value>2||(!RTAL_USB_MIDI&&value==JOVI_EXT_USB))return;c=jovi_field(c,4,3,value);break;
    case 2: if(value<0||value>4)return;c=jovi_field(c,6,7,value);c=jovi_learn_mirror(c,rtal_host_learn_get(value));atomic_store(&midi_armed,0);break;
    case 3: atomic_store(&midi_armed,1);return;
    case 4: learn_assign(jovi_target(c),JOVI_LEARN_EMPTY);c=jovi_learn_mirror(c,JOVI_LEARN_EMPTY);atomic_store(&midi_armed,0);break;
    case 5: silence();clock_wait=0;transport_paused=0;atomic_store(&midi_armed,0);return;
    default:return;
    }
    if(jovi_base(c)!=jovi_base(old)){rtal_midi_clear();midi_bank[0]=midi_bank[1]=0;}
    if(jovi_clock_mode(c)!=jovi_clock_mode(old)){if(tx_running)midi_emit(0xfc);tx_running=0;clock_wait=0;transport_paused=0;memset(&ext_clock,0,sizeof ext_clock);midi_bpm=0;rtal_stop();}
    atomic_store(&midi_config,c);
}
static void midi_diag(void){uint32_t c=rtal_host_midi_config();report("MIDI BASE=%u CLOCK=%u BPM=%u LEARN_TARGET=%u LEARN_CC=%u LEARN_CH=%u LEARN_PORT=%u ARMED=%u DIN_RX=%u USB_RX=%u IGNORED=%u FAILED=%u RX_DROP=%u TX=%u TX_DROP=%u CLOCKS=%u CLOCK_LOST=%u RX_AGE_MAX_US=%u IDLE=%u",jovi_base(c)+1,jovi_clock_mode(c),midi_bpm,jovi_target(c),jovi_cc(c),jovi_learn_ch(c)+1,jovi_learn_port(c),rtal_host_midi_armed(),midi_received[0],midi_received[1],midi_ignored,midi_failed,atomic_load(&midi_drop),midi_tx_count,atomic_load(&midi_tx_drop),midi_clocks,midi_lost,midi_age_max,rtal_host_midi_idle());
    char map[5][24];for(unsigned p=0;p<5;p++){unsigned code=rtal_host_learn_get(p);if(code==JOVI_LEARN_EMPTY)strcpy(map[p],"--");else snprintf(map[p],sizeof map[p],"%s:CH%u:CC%u",(code>>11)?"USB":"DIN",((code>>7)&15u)+1,code&127u);}
    report("MIDI MAP LEAD=%s BASS=%s STRINGS=%s DRUMS=%s FX=%s",map[0],map[1],map[2],map[3],map[4]);
    report("MIDI RX FILTER_DIN=%u FILTER_USB=%u BENCH_FILTER=%u BOOT_FILTER=%u QUEUE_PEAK=%u QUEUE_CAP=%u RECOVERY=%u SERVICE_MAX=%u",atomic_load(&midi_prefilter[0]),atomic_load(&midi_prefilter[1]),atomic_load(&midi_bench_filter),atomic_load(&midi_boot_filter),atomic_load(&midi_queue_peak),MIDI_RX_CAPACITY,midi_recoveries,midi_service_max);
}
static void midi_dispatch(jovi_midi_msg m){
    if(m.port>1)return;midi_received[m.port]++;uint32_t age=(uint32_t)esp_timer_get_time()-m.us;if(age<0x80000000u&&age>midi_age_max)midi_age_max=age;
    if(bench.active){midi_ignored++;return;}
    if(jovi_lib_busy()&&(m.st==0xfa||m.st==0xfb||((m.st&0xf0)==0x90&&m.b)||((m.st&0xf0)==0xb0&&m.a==85&&m.b>=64))){lib_lock_reject++;return;}
    uint32_t c=rtal_host_midi_config();unsigned mode=jovi_clock_mode(c);
    if(m.st>=0xf8){
        if(m.st==0xff){silence();clock_wait=0;transport_paused=0;return;}
        if(mode!=m.port+1){midi_ignored++;return;}
        if(m.st==0xf8){midi_clocks++;unsigned bpm=jovi_clock_pulse(&ext_clock,m.us);if(bpm){midi_bpm=bpm;rtal_midi_tempo(bpm);}if(clock_wait)clock_deadline=m.us+1000000u;}
        else if(m.st==0xfa){rtal_stop();rtal_midi_clear();rtal_play();clock_wait=1;clock_deadline=m.us+1000000u;transport_paused=0;}
        else if(m.st==0xfc){uint32_t q;unsigned u,run;rtal_midi_position(&q,&u,&run);transport_paused=run||clock_wait||transport_paused;rtal_stop();clock_wait=0;}
        else if(m.st==0xfb){if(transport_paused)rtal_midi_continue();else rtal_play();clock_wait=1;clock_deadline=m.us+1000000u;transport_paused=0;}
        return;
    }
    unsigned ch=m.st&15u,type=m.st&0xf0u;int part=jovi_part(c,ch);
    if(type==0xb0&&part==0&&m.a==32){if(m.b<2)midi_bank[m.port]=m.b;else midi_ignored++;return;}
    if(type==0xb0&&m.a<120&&m.a!=32&&atomic_load(&midi_armed)){
        unsigned code=jovi_learn_code(m.port,ch,m.a);learn_assign(jovi_target(c),code);atomic_store(&midi_config,jovi_learn_mirror(c,code));atomic_store(&midi_armed,0);rtal_midi_level(jovi_target(c),m.b);return;
    }
    if(type==0xb0){int target=learn_match(m.port,ch,m.a);if(target>=0){rtal_midi_level(target,m.b);return;}}
    if(part<0){midi_ignored++;return;}
    if(type==0x90||type==0x80){if(!rtal_midi_note(m.port,part,ch,m.a,type==0x90?m.b:0))midi_failed++;}
    else if(type==0xb0){
        if(part==0&&m.a>=80&&m.a<=83){if(m.b>=64)rtal_midi_section(m.a-80);}
        else if(part==0&&m.a==84){if(m.b>=64){silence();clock_wait=0;transport_paused=0;}}
        else if(part==0&&m.a==85){if(m.b>=64)rtal_play();else{rtal_stop();clock_wait=0;}}
        else if(part==0&&m.a>=86&&m.a<=90)rtal_midi_mute(m.a-86,m.b>=64);
        else if(part==0&&m.a>=95&&m.a<=99)rtal_mix_solo(m.a-95,m.b>=64);
        else if(part==0&&m.a>=20&&m.a<=23)rtal_mix_macro(m.a-20,m.b);
        else if(part==0&&m.a==24)volume=(m.b*100u+63u)/127u;
        else rtal_midi_cc(m.port,part,ch,m.a,m.b);
    }
    else if(type==0xe0)rtal_midi_bend(m.port,part,ch,m.a|((unsigned)m.b<<7));
    else if(type==0xc0&&part==0){if(midi_bank[m.port])library_load(JOVI_FACTORY+m.a,1);else if(m.a<JOVI_FACTORY)library_load(m.a,1);else midi_ignored++;}
    else midi_ignored++;
}
static void midi_service(void){
    if(atomic_exchange(&midi_overflow,0)){rtal_midi_clear();xQueueReset(midi_rx);midi_recoveries++;}
    jovi_midi_msg m;unsigned max=uxQueueMessagesWaiting(midi_rx)>32u?12u:8u,processed=0;
    jovi_midi_msg pc={0};unsigned have_pc=0;
    while(processed<max&&xQueueReceive(midi_rx,&m,0)==pdTRUE){
        processed++;
        if((m.st&0xf0)==0xc0&&jovi_part(rtal_host_midi_config(),m.st&15u)==0&&(midi_bank[m.port]?jovi_lib_get(m.a)!=NULL:m.a<JOVI_FACTORY)){
            if(have_pc){midi_pc_coalesced++;midi_received[pc.port]++;}pc=m;have_pc=1;continue;
        }
        if(have_pc){midi_dispatch(pc);have_pc=0;midi_dispatch(m);break;}midi_dispatch(m);
    }if(have_pc)midi_dispatch(pc);
    if(processed>midi_service_max)midi_service_max=processed;
    if(!bench.active&&clock_wait&&(int32_t)((uint32_t)esp_timer_get_time()-clock_deadline)>=0){rtal_stop();clock_wait=0;midi_lost++;transport_paused=1;memset(&ext_clock,0,sizeof ext_clock);midi_bpm=0;}
}
static void midi_after_render(void){
    uint32_t q;unsigned u,run;rtal_midi_position(&q,&u,&run);
    unsigned mode=jovi_clock_mode(rtal_host_midi_config());
    unsigned enabled=!bench.active&&mode==JOVI_INT;
    if(!bench.active&&mode!=JOVI_INT&&run&&!clock_wait){clock_wait=1;clock_deadline=(uint32_t)esp_timer_get_time()+1000000u;}
    uint32_t tick=q*24u+u/400u;
    if(enabled&&run){
        if(!tx_running){midi_emit(q||u>=400?0xfb:0xfa);last_tick=tick;midi_emit(0xf8);}
        else if(tick!=last_tick){midi_emit(0xf8);last_tick=tick;}
        tx_running=1;
    }else if(tx_running){midi_emit(0xfc);tx_running=0;}
    /* Idle is conservative; actual flash scheduling also checks fresh GUI state. */
    atomic_store(&midi_idle,!run&&!bench.active&&rtal_midi_quiet()&&uxQueueMessagesWaiting(midi_rx)==0);
}
static void case_begin(void){silence();bench.phase=0;bench.age=0;memset(&test,0,sizeof test);report("CASE P%02u %s MODE=%s",bench.p,rtal_setup_name(bench.p),bench.mode==0?"SOLO_CHORD":bench.mode==1?"BAND":"BAND_CHORD");}
static void bench_begin(unsigned p,unsigned mode,unsigned lp,unsigned lm,unsigned n){
    if(bench.active||jovi_lib_busy()){report("BUSY: benchmark or storage");return;}
    rtal_record_export(bench_record);bench_id=active_id;
    rtal_mix_flags(&bench_mute,&bench_solo);bench_volume=volume;
    rtal_panel_apply((rtal_panel_event_t){RTAL_MIX,32,0});volume=70;
    clock_wait=0;transport_paused=0;memset(&bench,0,sizeof bench);bench.active=1;atomic_store(&midi_bench_gate,1);bench.p=p;bench.mode=mode;bench.last_p=lp;bench.last_mode=lm;bench.nmeasure=n;bench.drop0=atomic_load(&report_drop);bench.cmd0=atomic_load(&command_drop);case_begin();
}
static void bench_restore(void){unsigned imported=rtal_record_import(bench_record);if(validation.active)validation.restore_import=imported;active_id=bench_id;pc_new_epoch();volume=bench_volume;
    for(unsigned p=0;p<5;p++){if(bench_mute&(1u<<p))rtal_midi_mute(p,1);if(bench_solo&(1u<<p))rtal_mix_solo(p,1);}
}
static void validation_begin(unsigned plan){
    rtal_resource_t r;rtal_resource(&r);
    if(bench.active||jovi_lib_busy()||!rtal_midi_quiet()||!r.enabled||uxQueueMessagesWaiting(midi_rx)) {report("VALIDATE REFUSED: STOP / RELEASE / AUTO / STORAGE IDLE / MIDI IDLE");return;}
    rtal_record_export(bench_record);
    if(!rtal_pc_record_valid(bench_record)||!rtal_memory_ready()){report("VALIDATE REFUSED: RECORD OR MEMORY INVALID");return;}
    memset(&validation,0,sizeof validation);validation.active=1;validation.plan=plan;validation.stage=plan==2?2:1;
    validation.started=h_ms();validation.drops=atomic_load(&report_drop);validation.cmds=atomic_load(&command_drop);validation.panel_overflows=panel_overflow;
    validation.start_internal=validation_ram();validation.start_psram=validation_psram();validation.cache_online=jovi_lib_online();validation.live_before=live;rtal_diag(&validation.engine_before);
    report("VALIDATE BEGIN PLAN=%u STAGE=%u AUDIO_CASES=%u; mute external mixer if needed; STOP aborts",plan,validation.stage,plan==3?192:96);
    bench_begin(0,0,JOVI_FACTORY-1,2,validation.stage==1?MEASURE:2048);
    validation.pre_ok=validation_preflight();
}
static void bench_abort(void){unsigned was=bench.active;unsigned restoring=validation.active&&bench.phase==4;if(was)report("ABORT CASES=%u PASS=%u FAIL=%u",bench.count,bench.pass,bench.fail);bench.active=0;silence();if(was&&!restoring)bench_restore();atomic_store(&midi_bench_gate,0);clock_wait=0;transport_paused=0;if(validation.active)validation_finish(1);}
static void case_finish(unsigned setup_timeout){
    rtal_engine_diag_t d;rtal_diag(&d);
    unsigned silent=(test.peak_l<32 && test.peak_r<32), blank=(bench.p==JOVI_BLANK && bench.mode==1);
    unsigned transport_ok=(d.running==(bench.mode!=0));
    uint32_t par=d.parallel_blocks-bench.before.parallel_blocks, fallback=d.parallel_fallbacks-bench.before.parallel_fallbacks, rel=d.release_refused-bench.before.release_refused, ce=d.command_errors-bench.before.command_errors, ee=d.event_errors-bench.before.event_errors, sf=d.seq_faults-bench.before.seq_faults, sd=d.seq_dropped-bench.before.seq_dropped, sb=d.seq_base_errors-bench.before.seq_base_errors, be=d.backend_errors-bench.before.backend_errors, clip=d.clipped-bench.before.clipped, clamp=d.clamped-bench.before.clamped;
    bool ok=!setup_timeout && test.n==bench.nmeasure && !test.late && !test.gap && !test.write_err && !test.short_write && !test.host_clip && !fallback && d.parallel_inline==bench.before.parallel_inline && d.rejected==bench.before.rejected && d.rejected_notes==bench.before.rejected_notes && !d.parallel_failed && par>0 && !rel && !ce && !ee && !sf && !sd && !sb && !be && !clip && !clamp && (!silent||blank) && transport_ok;
    stats_line("CASE_AUDIO",&test);
    rtal_resource_t r;rtal_resource(&r);report("CASE_RESOURCE MODE=%s LEAD_CAP=%u RESERVE=%u DENIED=%u RECLAIMED=%u",r.enabled?"AUTO":"ORIGINAL",(unsigned)r.cap[1],(unsigned)r.reserve,(unsigned)(r.denied-bench.resource_before.denied),(unsigned)(r.reclaimed-bench.resource_before.reclaimed));
    report("RESULT P%02u MODE=%u %s PAR=%lu FALLBACK=%lu PAR_FAIL=%lu REJECT=%lu RELEASE_REFUSED=%lu CMD_ERR=%lu EVT_ERR=%lu SEQ_FAULT=%lu SEQ_DROP=%lu SEQ_BASE=%lu BACKEND=%lu NOTE_REJECT=%lu MIX_CLIP=%lu MIX_CLAMP=%lu SILENT=%u BLANK_OK=%u RUN=%lu TIMEOUT=%u LAST_ERR=%ld",bench.p,bench.mode,ok?"PASS":"FAIL",(unsigned long)par,(unsigned long)fallback,(unsigned long)d.parallel_failed,(unsigned long)(d.rejected-bench.before.rejected),(unsigned long)rel,(unsigned long)ce,(unsigned long)ee,(unsigned long)sf,(unsigned long)sd,(unsigned long)sb,(unsigned long)be,(unsigned long)(d.rejected_notes-bench.before.rejected_notes),(unsigned long)clip,(unsigned long)clamp,silent,blank,(unsigned long)d.running,setup_timeout,(long)d.last_error);
    bench.count++;if(ok)bench.pass++;else bench.fail++;
    if(validation.active){validation.cases++;validation.pass+=ok;validation.fail+=!ok;validation.blocks+=test.n;validation.late_cases+=test.late!=0;validation.late_blocks+=test.late;if(test.work_max>validation.work_max)validation.work_max=test.work_max;}
    if(bench.p==bench.last_p && bench.mode==bench.last_mode){
        if(validation.active){
            report("SUMMARY CASES=%u PASS=%u FAIL=%u REPORT_DROP=%u CMD_DROP=%u",bench.count,bench.pass,bench.fail,atomic_load(&report_drop)-bench.drop0,atomic_load(&command_drop)-bench.cmd0);
            report("VALIDATE STAGE %u CASES=%u PASS=%u FAIL=%u",validation.stage,bench.count,bench.pass,bench.fail);
            if(validation.plan==3&&validation.stage==1){
                validation.stage=2;bench.p=bench.mode=bench.count=bench.pass=bench.fail=0;bench.nmeasure=2048;bench.drop0=atomic_load(&report_drop);bench.cmd0=atomic_load(&command_drop);case_begin();return;
            }
            silence();bench_restore();bench.phase=4;bench.age=0;return;
        }
        bench.active=0;silence();bench_restore();atomic_store(&midi_bench_gate,0);report("SUMMARY CASES=%u PASS=%u FAIL=%u REPORT_DROP=%u CMD_DROP=%u",bench.count,bench.pass,bench.fail,atomic_load(&report_drop)-bench.drop0,atomic_load(&command_drop)-bench.cmd0);return;
    }
    if(++bench.mode>=3){bench.mode=0;bench.p++;}case_begin();
}
static void bench_tick(void){
    if(!bench.active)return;
    bench.age++;
    if(validation.active&&bench.phase==4){
        if(bench.age<SETTLE)return;
        if(!rtal_midi_quiet()&&bench.age<1720)return;
        uint8_t restored[JOVI_RECORD_BYTES];rtal_record_export(restored);unsigned m,solo;rtal_mix_flags(&m,&solo);
        /* Bytes 4..6 are UI page/octave/latch, deliberately transient. */
        validation.restore_ok=validation.restore_import&&rtal_midi_quiet()&&active_id==bench_id&&jovi_lib_selected()==bench_id&&volume==bench_volume&&m==bench_mute&&solo==bench_solo&&!memcmp(restored,bench_record,4)&&!memcmp(restored+7,bench_record+7,JOVI_RECORD_BYTES-7);
        report("VALIDATE RESTORE ID=%u RECORD_AND_MIX=%u STOPPED=%u",active_id,validation.restore_ok,rtal_midi_quiet());
        bench.active=0;atomic_store(&midi_bench_gate,0);validation_finish(0);return;
    }
    /* Validate one cache slot per settling block, outside timed cases. */
    if(validation.active&&validation.cache_slots<JOVI_USERS&&bench.phase==0){
        unsigned slot=validation.cache_slots++;const jovi_record*r=jovi_lib_get(slot);
        if(r){validation.cache_used++;if(!jovi_record_valid(r,slot)||!rtal_pc_record_valid(r->data)){validation.cache_bad++;report("VALIDATE CACHE INVALID U%03u",slot);}}
        if(validation.cache_slots==JOVI_USERS){if(validation.cache_used!=jovi_lib_count())validation.cache_bad++;report("VALIDATE CACHE %s SLOTS=%u USED=%u BAD=%u",validation.cache_online?(validation.cache_bad?"FAIL":"PASS"):"OFFLINE",validation.cache_slots,validation.cache_used,validation.cache_bad);}
    }
    /* Keep all original phase transitions and final checks, but don't build
       an unused full diagnostic snapshot for each measured audio block. */
    if(bench.phase==0){
        if(bench.age>=SETTLE){unsigned m,s;rtal_mix_flags(&m,&s);if(m||s){if(bench.age>=1720){rtal_diag(&bench.before);rtal_resource(&bench.resource_before);case_finish(1);}else rtal_panel_apply((rtal_panel_event_t){RTAL_MIX,32,0});return;}rtal_factory_recall(bench.p);bench.phase=1;bench.age=0;}
        return;
    }
    if(bench.phase==3){if(test.n>=bench.nmeasure)case_finish(0);return;}
    if(bench.age<SETTLE)return;
    rtal_engine_diag_t d;rtal_diag(&d);
    switch(bench.phase){
    case 1: if(bench.age>=SETTLE && !d.pending && rtal_current_setup()==bench.p){bench.before=d;rtal_resource(&bench.resource_before);if(bench.mode)rtal_benchmark_play(bench.mode); if(bench.mode!=1)chord_on();bench.phase=2;bench.age=0;}else if(bench.age>=1720){bench.before=d;rtal_resource(&bench.resource_before);case_finish(1);}break;
    case 2: if(bench.age>=SETTLE && d.running==(bench.mode!=0)){memset(&test,0,sizeof test);bench.phase=3;bench.age=0;}else if(bench.age>=1720){case_finish(1);}break;
    }
}
static void hello(void){report(RTAL_PRODUCT_SHORT " " RTAL_VERSION " | 44100 / 256 | I2S32 STEREO | DYNAMIC DUAL CORE | FACTORY 32 | TOUCH PANEL");report("@HELLO @DIAG @RESOURCE @MODE 0|1 @LIST @LOAD 0..31 @PLAY @STOP @PANIC @NOTE 0..127 0..127 @CHORD @VOL 0..100 @BENCH (96 cases) @FULL (96 long cases) @TEST p 0..2 @TESTLONG p 0..2 @RESETSTATS");report("@MIDISTATS @MIDI BASE 1..12 @MIDI CLOCK 0..2 @MIDI TARGET 0..4 @MIDI LEARN @MIDI CLEAR @MIDI PANIC");report("@LIBSTATS @USERS 0..15 @USER 0..127 @SAVE slot @SAVEAS slot NAME @COPY from to @RENAME slot NAME @DELETE slot @SDSTATS @BOOTSTATS");report("@MIXSTATS @MIX LEVEL 0..5 0..100 @MIX MUTE/SOLO 0..4 0|1 @MIX ALL @MACRO 0..3 0..127");report("@SEQSTATS (sequencer grid and edit dispatch)");report("@VALIDATE (192 cases) @VALIDATE QUICK (96) @VALIDATE LONG (96) @VALIDATE STATUS; @STOP abort");report("@PCSTATE @PCLIST @PCEDIT2 @PCMIX @PCSTATS @PCEXPORT @PCPUT @PCCHUNK @PCCOMMIT (Studio protocol 3)");}
static void mix_diag(void){
    if(!panel||!panel->seq){report("MIX SNAPSHOT unavailable");return;}
    report("MIX LEVEL LEAD=%u BASS=%u STRINGS=%u DRUMS=%u FX=%u MASTER=%u MUTE=%02X SOLO=%02X",panel->mix_level[0],panel->mix_level[1],panel->mix_level[2],panel->mix_level[3],panel->mix_level[4],panel->volume,panel->mix_mute,panel->mix_solo);
    report("MIX PEAK LEAD=%u BASS=%u STRINGS=%u DRUMS=%u FX=%u MASTER_PRE=%u SNAP=%lu",panel->mix_peak[0],panel->mix_peak[1],panel->mix_peak[2],panel->mix_peak[3],panel->mix_peak[4],panel->mix_peak[5],(unsigned long)panel->seq);
}
/* PC requests are opt-in and processed by the same audio owner as TFT/MIDI.
 * Setup transfer uses a short bounded staging buffer, no filesystem access here. */
static uint8_t pc_payload[JOVI_RECORD_BYTES];
static char pc_name[24];
static unsigned pc_slot,pc_offset,pc_upload;
static uint32_t pc_crc,pc_time,pc_key_deadline;
static unsigned pc_key=255;
static void pc_key_service(void){if(pc_key<27&&(int32_t)(h_ms()-pc_key_deadline)>=0){rtal_panel_apply((rtal_panel_event_t){RTAL_KEY,(uint8_t)pc_key,0});pc_key=255;}}
/* Absolute mixer controls have stable target identity independent of page,
 * musical cursor and other parameter changes. No full record hash needed. */
static int pc_mix_valid(unsigned a,int v){
    return (a<6&&v>=0&&v<=100)||(((a>=16&&a<21)||(a>=24&&a<29))&&(v==0||v==1))||(a==32&&v==0);
}
static int pc_mix_apply(unsigned a,int v){
    unsigned m,s;
    if(a<5&&v>=0&&v<=100){rtal_mix_level(a,v,0);return 1;}
    if(a==5&&v>=0&&v<=100){volume=(uint32_t)v;return 1;}
    if(a>=16&&a<21&&(v==0||v==1)){rtal_midi_mute(a-16,v);rtal_mix_flags(&m,&s);return !!(m&(1u<<(a-16)))==v;}
    if(a>=24&&a<29&&(v==0||v==1)){rtal_mix_solo(a-24,v);rtal_mix_flags(&m,&s);return !!(s&(1u<<(a-24)))==v;}
    if(a==32&&v==0){if(!rtal_panel_apply((rtal_panel_event_t){RTAL_MIX,32,0}))return 0;rtal_mix_flags(&m,&s);return !(m||s);}
    return 0;
}
static int pc_command(const char*s){
    unsigned id,kind,a,offset;unsigned long tag,crc,epoch;int v;char tail,hex[61],name[24];
    if(!strcmp(s,"@PCSTATS")){
        report("PC STATS EPOCH=%lu MIX_OK=%lu MIX_REFUSED=%lu EDIT_OK=%lu EDIT_REFUSED=%lu",(unsigned long)pc_epoch,(unsigned long)pc_mix_ok,(unsigned long)pc_mix_refused,(unsigned long)pc_edit_ok,(unsigned long)pc_edit_refused);return 1;
    }
    if(!strncmp(s,"@PCMIX ",7)){
        const char*why="INVALID";
        if(sscanf(s,"@PCMIX %lu %u %u %d %c",&tag,&id,&a,&v,&tail)==4){
            if(bench.active)why="BENCH";
            else if(jovi_lib_busy())why="STORAGE";
            else if(id!=active_id)why="PROGRAM";
            else if(tag!=pc_epoch)why="RECALL";
            else if(pc_mix_valid(a,v))why=pc_mix_apply(a,v)?NULL:"ENGINE";
        }
        if(why){pc_mix_refused++;report("PCMIX REFUSED %s",why);}
        else {pc_mix_ok++;report("PCMIX OK %u %d",a,v);}return 1;
    }
    int modern=sscanf(s,"@PCEDIT2 %lu %lu %u %u %u %d %c",&epoch,&tag,&id,&kind,&a,&v,&tail)==6;
    if(modern||sscanf(s,"@PCEDIT %lu %u %u %u %d %c",&tag,&id,&kind,&a,&v,&tail)==5){
        int ok=0;
        const char*why=bench.active?"BENCH":jovi_lib_busy()?"STORAGE":id!=active_id?"PROGRAM":modern&&epoch!=pc_epoch?"RECALL":(!(modern&&kind==RTAL_PAGE)&&tag!=rtal_pc_context())?"CONTEXT":"INVALID";
        if(!strcmp(why,"INVALID")&&a<=255&&v>=-32768&&v<=32767){
            switch(kind){
            case RTAL_PAGE:
                rtal_panel_apply((rtal_panel_event_t){RTAL_RELEASE,0,0});pc_key=255;
                ok=rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,(uint8_t)a,0});break;
            case RTAL_KEY:
                if(pc_key==255&&a<27&&v>0&&v<=127){ok=rtal_panel_apply((rtal_panel_event_t){RTAL_KEY,(uint8_t)a,(int16_t)v});if(ok){pc_key=a;pc_key_deadline=h_ms()+180u;}}break;
            case RTAL_PARAM_STEP: case RTAL_SECTION: case RTAL_BUTTON:
                ok=rtal_panel_apply((rtal_panel_event_t){(uint8_t)kind,(uint8_t)a,(int16_t)v});break;
            case RTAL_ENCODER: if(a<=HB_ENC_ALGORITHM)ok=rtal_panel_apply((rtal_panel_event_t){RTAL_ENCODER,(uint8_t)a,(int16_t)v});break;
            case RTAL_SEQUENCE: ok=rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,(uint8_t)a,(int16_t)v});break;
            case RTAL_MIX:
                ok=pc_mix_apply(a,v);break;
            }
        }if(ok){pc_edit_ok++;report("PCEDIT OK");}else{pc_edit_refused++;report("PCEDIT REFUSED %s",why);}return 1;
    }
    if(!strcmp(s,"@PCEXPORT")||sscanf(s,"@PCEXPORT %u %c",&id,&tail)==1){
        if(bench.active||jovi_lib_busy()){report("PCEXPORT ERROR BUSY");return 1;}
        uint8_t payload[JOVI_RECORD_BYTES];const char*n=NULL;unsigned slot=0;
        if(!strcmp(s,"@PCEXPORT")){rtal_record_export(payload);slot=active_id>=JOVI_FACTORY?active_id-JOVI_FACTORY:0;const jovi_record*r=active_id>=JOVI_FACTORY?jovi_lib_get(slot):NULL;n=r?r->name:rtal_setup_name(rtal_current_setup());}
        else {const jovi_record*r=id<128?jovi_lib_get(id):NULL;if(!r){report("PCEXPORT ERROR EMPTY");return 1;}slot=id;n=r->name;memcpy(payload,r->data,sizeof payload);}
        char data[481],nh[47];jovi_pc_hex(data,payload,sizeof payload);jovi_pc_hex(nh,n,strlen(n));report("PCEXPORT OK %u %s %s",slot,nh,data);return 1;
    }
    if(!strncmp(s,"@PCPUT ",7)){
        pc_upload=0;memset(name,0,sizeof name);
        if(sscanf(s+7,"%u %lu %23[^\n]",&id,&crc,name)==3&&id<128&&crc<=UINT32_MAX&&!bench.active&&!jovi_lib_busy()&&jovi_lib_online()&&!jovi_lib_get(id)&&rtal_midi_quiet()){
            pc_slot=id;pc_crc=(uint32_t)crc;pc_offset=0;pc_time=h_ms();lib_name_copy(pc_name,name);pc_upload=1;report("PCPUT OK");
        }else report("PCPUT ERROR STOP/EMPTY/SD");return 1;
    }
    if(!strncmp(s,"@PCCHUNK ",9)){
        if(pc_upload&&h_ms()-pc_time<=10000u&&sscanf(s+9,"%u %60s %c",&offset,hex,&tail)==2&&offset==pc_offset&&offset<=JOVI_RECORD_BYTES-30&&jovi_pc_unhex(pc_payload+offset,hex,30)){
            pc_offset+=30;pc_time=h_ms();report("PCCHUNK OK %u",pc_offset);
        }else {pc_upload=0;report("PCCHUNK ERROR");}return 1;
    }
    if(!strcmp(s,"@PCABORT")){pc_upload=0;report("PCABORT OK");return 1;}
    if(!strcmp(s,"@PCCOMMIT")){
        int ok=pc_upload&&h_ms()-pc_time<=10000u&&pc_offset==JOVI_RECORD_BYTES&&jovi_crc(pc_payload,JOVI_RECORD_BYTES)==pc_crc&&rtal_pc_record_valid(pc_payload)&&!bench.active&&!jovi_lib_busy()&&jovi_lib_online()&&!jovi_lib_get(pc_slot)&&rtal_midi_quiet();pc_upload=0;
        if(ok){jovi_record r={0};r.present=1;lib_name_copy(r.name,pc_name);memcpy(r.data,pc_payload,sizeof r.data);ok=jovi_lib_submit(pc_slot,&r,0);}
        if(ok)report("PCCOMMIT PENDING U%03u",pc_slot);else report("PCCOMMIT ERROR");return 1;
    }
    if(!strncmp(s,"@PC",3)){report("PC ERROR INVALID");return 1;}return 0;
}
static void command(const char *s){
    if(!strncmp(s,"@PC",3)&&pc_command(s))return;
    unsigned a,b,k;int v;char extra;
    if(sscanf(s,"@PANEL %u %u %d %c",&k,&a,&v,&extra)==3 && k<=RTAL_SEQUENCE && a<=255 && v>=-32768 && v<=32767){
        if(k==RTAL_TRANSPORT && a==0){bench_abort();return;}
        if(bench.active){if(k==RTAL_RELEASE || (k==RTAL_KEY && v==0))return;return;}
        if(jovi_lib_busy()&&((k==RTAL_TRANSPORT&&a==1)||(k==RTAL_KEY&&v>0))){lib_lock_reject++;report("LIB WRITING; PLAY/KEY blocked");return;}
        if(k==RTAL_SEQUENCE){if(jovi_lib_busy()||v<0||(unsigned)(v>>4)!=active_id||!rtal_panel_apply((rtal_panel_event_t){RTAL_SEQUENCE,(uint8_t)a,(int16_t)(v&15)})){seq_refused++;report("SEQ EDIT REFUSED");}else seq_accepted++;return;}
        if(k==RTAL_MIDI_CONFIG){midi_settings(a,v);return;}
        if(k==RTAL_LIBRARY){if(a==0&&v>=0&&v<JOVI_TOTAL)library_load(v,0);else if(a==1&&v>=0&&v<128)library_write(0,v,0,NULL,1);else if(a==2&&v>=0&&v<128)library_write(3,v,0,NULL,0);else if(a==3&&v>=0&&v<128)library_write(0,v,0,NULL,0);return;}
        if(k==RTAL_PRESET){library_load(a,0);return;}
        if(k==RTAL_ENCODER&&a==HB_ENC_PRESETS){library_next(v);return;}
        if(k==RTAL_VOLUME && v>=0 && v<=100){volume=(uint32_t)v;return;}
        if(k==RTAL_MIX && a==5 && v>=0&&v<=100){volume=(uint32_t)v;return;}
        if(k==RTAL_MIX && a==13 && v>=-16&&v<=16){int n=(int)volume+v;volume=n<0?0:n>100?100:n;return;}
        if(k==RTAL_PRESET || k==RTAL_PAGE)rtal_panel_apply((rtal_panel_event_t){RTAL_RELEASE,0,0});
        (void)rtal_panel_apply((rtal_panel_event_t){(uint8_t)k,(uint8_t)a,(int16_t)v});return;
    }
    if(!strcmp(s,"@SEQSTATS")){report("SEQ EDIT ACCEPTED=%u REFUSED=%u",seq_accepted,seq_refused);if(panel&&panel->seq){const rtal_seq_view_t*q=&panel->sequence;report("SEQ VIEW PAGE=%u MODE=%u COUNT=%u CURSOR=%u PLAYING=%u PATTERN=%u SECTION=%u ON=%u FLAGS=%02X BARS=%u",panel->page,q->mode,q->count,q->cursor,q->playing,q->pattern,q->section,q->on,q->flags,q->bars);}return;}
    if(!strcmp(s,"@MIXSTATS")){mix_diag();return;}if(!strcmp(s,"@LIBSTATS")){report("LIB ACTIVE=%u ONLINE=%u USERS=%u BUSY=%u STATUS=%u BANK_DIN=%u BANK_USB=%u PC_COALESCED=%u LOADS=%u REFUSED=%u WRITE_LOCK=%u",active_id,jovi_lib_online(),jovi_lib_count(),jovi_lib_busy(),jovi_lib_status(),midi_bank[0],midi_bank[1],midi_pc_coalesced,lib_load_count,lib_load_refused,lib_lock_reject);return;}if(!strcmp(s,"@MIDISTATS")){midi_diag();return;}if(!strcmp(s,"@HELLO")){hello();return;}if(!strcmp(s,"@DIAG")){diag();return;}if(!strcmp(s,"@RESOURCE")){resource_line();return;}if(!strcmp(s,"@STOP")){bench_abort();return;}if(!strcmp(s,"@PANIC")){bench_abort();return;}
    if(!strcmp(s,"@VALIDATE STATUS")){validation_status();return;}
    if(bench.active){report("BUSY: @STOP aborts test");return;}
    if(!strcmp(s,"@VALIDATE"))validation_begin(3);
    else if(!strcmp(s,"@VALIDATE QUICK"))validation_begin(1);
    else if(!strcmp(s,"@VALIDATE LONG"))validation_begin(2);
    else if(sscanf(s,"@MIDI BASE %u %c",&a,&extra)==1&&a>=1&&a<=12)midi_settings(0,a);
    else if(sscanf(s,"@MIDI CLOCK %u %c",&a,&extra)==1&&a<=2)midi_settings(1,a);
    else if(sscanf(s,"@MIDI TARGET %u %c",&a,&extra)==1&&a<=4)midi_settings(2,a);
    else if(!strcmp(s,"@MIDI LEARN"))midi_settings(3,0);
    else if(!strcmp(s,"@MIDI CLEAR"))midi_settings(4,0);
    else if(!strcmp(s,"@MIDI PANIC"))midi_settings(5,0);
    else if(sscanf(s,"@MIX LEVEL %u %u %c",&a,&b,&extra)==2&&a<6&&b<=100){if(a==5)volume=b;else rtal_mix_level(a,b,0);}
    else if(sscanf(s,"@MIX MUTE %u %u %c",&a,&b,&extra)==2&&a<5&&b<=1)rtal_midi_mute(a,b);
    else if(sscanf(s,"@MIX SOLO %u %u %c",&a,&b,&extra)==2&&a<5&&b<=1)rtal_mix_solo(a,b);
    else if(!strcmp(s,"@MIX ALL"))rtal_panel_apply((rtal_panel_event_t){RTAL_MIX,32,0});
    else if(sscanf(s,"@MACRO %u %u %c",&a,&b,&extra)==2&&a<4&&b<128)rtal_mix_macro(a,b);
    else if(!strcmp(s,"@LIST")){char line[RTAL_REPORT_SIZE];size_t n=0;for(unsigned i=0;i<rtal_setup_count();i++){n+=(size_t)snprintf(line+n,sizeof line-n,"P%02u=%s%s",i,rtal_setup_name(i),i%8==7?"":" | ");if(i%8==7){report("%s",line);n=0;}}}
    else if(sscanf(s,"@MODE %u %c",&a,&extra)==1&&a<=1){silence();rtal_resource_mode(a);report("RESOURCE MODE=%s",a?"AUTO":"ORIGINAL");}
    else if(!strcmp(s,"@PLAY")){if(jovi_lib_busy()){lib_lock_reject++;report("LIB WRITING; PLAY blocked");}else{rtal_play();report("PLAY REQUEST");}}
    else if(!strcmp(s,"@CHORD")){if(jovi_lib_busy()){lib_lock_reject++;report("LIB WRITING; CHORD blocked");}else{rtal_live_release();chord_on();report("CHORD ON");}}
    else if(!strcmp(s,"@BENCH"))bench_begin(0,0,JOVI_FACTORY-1,2,MEASURE);
    else if(!strcmp(s,"@FULL"))bench_begin(0,0,JOVI_FACTORY-1,2,2048);
    else if(!strcmp(s,"@RESETSTATS")){memset(&live,0,sizeof live);wait_max=wait_count=0;wait_sum=0;report("STATS RESET");}
    else if(sscanf(s,"@LOAD %u %c",&a,&extra)==1&&a<JOVI_FACTORY)library_load(a,0);
    else if(sscanf(s,"@USER %u %c",&a,&extra)==1&&a<128)library_load(JOVI_FACTORY+a,0);
    else if(sscanf(s,"@SAVE %u %c",&a,&extra)==1&&a<128)library_write(0,a,0,NULL,1);
    else if(!strncmp(s,"@SAVEAS ",8)){char name[24]={0};if(sscanf(s+8,"%u %23[^\n]",&a,name)==2&&a<128)library_write(0,a,0,name,0);else report("USE @SAVEAS 0..127 NAME");}
    else if(sscanf(s,"@COPY %u %u %c",&a,&b,&extra)==2&&a<128&&b<128)library_write(1,b,a,NULL,0);
    else if(!strncmp(s,"@RENAME ",8)){char name[24]={0};if(sscanf(s+8,"%u %23[^\n]",&a,name)==2&&a<128)library_write(2,a,0,name,0);else report("USE @RENAME 0..127 NAME");}
    else if(sscanf(s,"@DELETE %u %c",&a,&extra)==1&&a<128)library_write(3,a,0,NULL,0);
    else if(sscanf(s,"@USERS %u %c",&a,&extra)==1&&a<16){char line[RTAL_REPORT_SIZE];size_t pos=0;for(unsigned i=a*8;i<a*8+8;i++){const jovi_record*r=jovi_lib_get(i);pos+=(size_t)snprintf(line+pos,sizeof line-pos,"U%03u=%s | ",i,r?r->name:"EMPTY");}report("%s",line);}
    else if(sscanf(s,"@NOTE %u %u %c",&a,&b,&extra)==2&&a<128&&b<128){if(jovi_lib_busy()&&b){lib_lock_reject++;report("LIB WRITING; NOTE blocked");}else{orrery_module.note(0,a,b);report("NOTE %u %u",a,b);}}
    else if(sscanf(s,"@VOL %u %c",&a,&extra)==1&&a<=100){volume=a;report("VOLUME %u",volume);}
    else if(sscanf(s,"@TEST %u %u %c",&a,&b,&extra)==2&&a<JOVI_FACTORY&&b<3)bench_begin(a,b,a,b,MEASURE);
    else if(sscanf(s,"@TESTLONG %u %u %c",&a,&b,&extra)==2&&a<JOVI_FACTORY&&b<3)bench_begin(a,b,a,b,15000u);
    else report("ERROR unknown/invalid command: %s",s);
}
/* TFT library keyboard commands are tagged internally. A test abort from
 * the panel still reports its requested validation outcome. */
static void dispatch_queued_command(const char *cmd){
    bool local=cmd[0]=='!' || !strncmp(cmd,"@PANEL ",7);
    panel_report_suppressed=local && !bench.active;
    command(cmd[0]=='!'?cmd+1:cmd);
    panel_report_suppressed=false;
}
static void audio_loop(void *unused){
    (void)unused;
    if(orrery_module.init(&HOST)){report("FATAL ENGINE INIT");vTaskDelete(NULL);return;}
    if(panel)rtal_panel_apply((rtal_panel_event_t){RTAL_PAGE,11,0});
    if(i2s_channel_enable(tx)!=ESP_OK){report("FATAL I2S ENABLE");vTaskDelete(NULL);return;}
    unsigned restore=jovi_lib_boot_id(),boot_stage=restore?1:0,boot_age=0;
    if(!boot_stage){report("SESSION RESTORED ID=0");hello();report("READY P%02u %s CPU=%d",rtal_current_setup(),rtal_setup_name(rtal_current_setup()),xPortGetCoreID());}
    unsigned consecutive=0;
    for(;;){
        int64_t start=esp_timer_get_time();uint32_t gap=previous_start && start-previous_start>2*BUDGET_US;previous_start=start;
        /* Init submits engine commands before the first render. Do not recall
         * a second scene until those commands have drained and the engine is
         * quiet; otherwise the initial command ring can overflow. Keep splash
         * and MIDI gate until recall settles. No SD calls here. */
        if(boot_stage){
            boot_age++;
            if(boot_stage==1&&boot_age>=8&&rtal_midi_quiet()){
                if(library_load(restore,0)){boot_stage=2;boot_age=0;}
                else {report("SESSION FALLBACK P00");boot_stage=0;}
            }else if(boot_stage==2&&rtal_midi_quiet()){
                report("SESSION RESTORED ID=%u",active_id);boot_stage=0;
            }else if(boot_age>=1720){report("SESSION RESTORE TIMEOUT STAGE=%u",boot_stage);boot_stage=0;}
            if(!boot_stage){atomic_store(&midi_boot_gate,0);hello();report("READY ID=%u CPU=%d",active_id,xPortGetCoreID());}
        }
        if(!boot_stage){
            pc_key_service();library_commit();unsigned prior=rtal_current_setup();char cmd[CMD_SIZE];if(xQueueReceive(commands,cmd,0)==pdTRUE)dispatch_queued_command(cmd);
            if(prior!=rtal_current_setup())rtal_midi_clear();
            midi_service();if(!bench.active&&jovi_clock_mode(rtal_host_midi_config())&&midi_bpm)rtal_midi_tempo(midi_bpm);bench_tick();
        }
        int64_t t=esp_timer_get_time();orrery_module.draw(0);uint32_t draw=(uint32_t)(esp_timer_get_time()-t);
        uint32_t capture_us=0;

        memset(mix,0,sizeof mix);t=esp_timer_get_time();rtal_render(mix,FRAMES);uint32_t dsp=(uint32_t)(esp_timer_get_time()-t);
        midi_after_render();
        uint32_t pl=0,pr=0,stereo=0,clip=0;
        for(unsigned i=0;i<FRAMES;i++){
            int32_t l=mix[2*i],r=mix[2*i+1];
            uint32_t al=l<0?0u-(uint32_t)l:(uint32_t)l,ar=r<0?0u-(uint32_t)r:(uint32_t)r;
            if(al>pl)pl=al;if(ar>pr)pr=ar;if(l!=r)stereo=1;
            if(l>32767){l=32767;clip++;}else if(l< -32768){l=-32768;clip++;}
            if(r>32767){r=32767;clip++;}else if(r< -32768){r=-32768;clip++;}
            pcm[2*i]=rtal_pcm_scale(l,volume);pcm[2*i+1]=rtal_pcm_scale(r,volume);
        }
        /* Musical draw/control above always runs. Only non-audio panel capture
           may wait for a cheaper block, using this block's measured work. */
        if(panel&&!boot_stage){
            uint32_t now=h_ms();
            uint32_t age=now-panel_last;
            int action=RTAL_SNAPSHOT_NONE;
            if(age>=100u){
                uint32_t elapsed=(uint32_t)(esp_timer_get_time()-start);
                action=rtal_snapshot_action(age,elapsed,BUDGET_US);
            }
            if(action==RTAL_SNAPSHOT_DEFER)panel_defer++;
            else if(action==RTAL_SNAPSHOT_CAPTURE || action==RTAL_SNAPSHOT_FORCE){
                if(xSemaphoreTake(panel_lock,0)==pdTRUE){
                    int64_t ct=esp_timer_get_time();
                    rtal_panel_capture(panel);if(!bench.active){panel->setup=(uint8_t)active_id;if(active_id>=JOVI_FACTORY){const jovi_record*r=jovi_lib_get(active_id-JOVI_FACTORY);if(r)lib_name_copy(panel->name,r->name);}}panel->seq=++panel_seq;panel->pc_epoch=pc_epoch;panel->volume=volume;
                    panel->bench=bench.active;panel->work_max=live.work_max;panel->late=live.late;
                    rtal_resource_t r;rtal_resource(&r);panel->denied=r.denied;
                    panel_overflow+=panel->overflow;xSemaphoreGive(panel_lock);
                    capture_us=(uint32_t)(esp_timer_get_time()-ct);
                    if(capture_us>panel_capture_max)panel_capture_max=capture_us;
                    if(action==RTAL_SNAPSHOT_FORCE)panel_forced++;
                    panel_last=now;
                }else panel_skip++; /* retry on next block, not after another 100 ms */
            }
        }
        uint32_t work=(uint32_t)(esp_timer_get_time()-start);size_t written=0;esp_err_t err=i2s_channel_write(tx,pcm,sizeof pcm,&written,100);
        blocks++;
        if(warm<WARM)warm++;else acc(&live,dsp,work,draw,gap,err!=ESP_OK,written!=sizeof pcm,pl,pr,stereo,clip,capture_us);
        if(bench.active && bench.phase==3)acc(&test,dsp,work,draw,gap,err!=ESP_OK,written!=sizeof pcm,pl,pr,stereo,clip,capture_us);
        if(work>BUDGET_US || err!=ESP_OK){if(++consecutive>=16){vTaskDelay(1);consecutive=0;}}else consecutive=0;
    }
}
int rtal_host_start(void){
    if(!rtal_memory_prepare()||!rtal_midi_prepare())return 6; /* PSRAM mandatory; no internal fallback */
    atomic_store(&midi_boot_gate,jovi_lib_boot_id()!=0);
    commands=xQueueCreate(12,CMD_SIZE);reports=xQueueCreate(12,RTAL_REPORT_SIZE);midi_rx=xQueueCreate(MIDI_RX_CAPACITY,sizeof(jovi_midi_msg));midi_tx=xQueueCreate(32,1);if(!commands||!reports||!midi_rx||!midi_tx)return 1;
    if(xTaskCreatePinnedToCore(job_loop,"orr_jobs",4096,NULL,20,&worker,0)!=pdPASS)return 2;
    i2s_chan_config_t c=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);c.dma_desc_num=3;c.dma_frame_num=FRAMES;c.auto_clear_after_cb=true;
    if(i2s_new_channel(&c,&tx,NULL)!=ESP_OK)return 3;
    i2s_std_config_t s={.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(FS),.slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,I2S_SLOT_MODE_STEREO),.gpio_cfg={.mclk=I2S_GPIO_UNUSED,.bclk=BCLK,.ws=WS,.dout=DOUT,.din=I2S_GPIO_UNUSED}};
    if(i2s_channel_init_std_mode(tx,&s)!=ESP_OK)return 4;
    if(xTaskCreatePinnedToCore(audio_loop,"orr_audio",12288,NULL,20,NULL,1)!=pdPASS)return 5;
    return 0;
}
void rtal_host_command(const char *line){char cmd[CMD_SIZE]={0};snprintf(cmd,sizeof cmd,"%s",line);if(!commands||xQueueSend(commands,cmd,0)!=pdTRUE)atomic_fetch_add(&command_drop,1);}
int rtal_host_report(char *out){return reports && xQueueReceive(reports,out,0)==pdTRUE;}

int rtal_host_panel_enable(void){
    if(panel)return 1;
    panel_lock=xSemaphoreCreateMutex();if(!panel_lock)return 0;
    panel=heap_caps_calloc(1,sizeof *panel,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!panel){vSemaphoreDelete(panel_lock);panel_lock=0;return 0;}return 1;
}
int rtal_host_panel_read(rtal_panel_frame_t *out){
    if(!panel||!out||xSemaphoreTake(panel_lock,0)!=pdTRUE)return 0;
    int fresh=panel->seq && out->seq!=panel->seq;if(fresh)memcpy(out,panel,sizeof *out);xSemaphoreGive(panel_lock);return fresh;
}
int rtal_host_panel_send(rtal_panel_event_t e){
    char cmd[CMD_SIZE]={0};snprintf(cmd,sizeof cmd,"@PANEL %u %u %d",(unsigned)e.kind,(unsigned)e.id,(int)e.value);
    return commands && xQueueSend(commands,cmd,0)==pdTRUE;
}

int rtal_host_library_send(const char *s){if(!s||strlen(s)>=CMD_SIZE-1)return 0;char cmd[CMD_SIZE]={0};cmd[0]='!';memcpy(cmd+1,s,strlen(s));return commands&&xQueueSend(commands,cmd,0)==pdTRUE;}
