/* SPDX-License-Identifier: GPL-3.0-only */
#include "../../src/rtal_touch.cpp"
#include "../../RTAL_JOVILABIUM_V0_8A.ino"
#include <cassert>
static bool mockSdBegun=false;
void rtal_sd_begin(){assert(lcdOK&&display.ready()&&frame);mockSdBegun=true;} void rtal_sd_service(){} void rtal_sd_stats(){} void rtal_sd_boot_stats(){}
extern "C" int rtal_host_library_send(const char*){return 1;}
static uint32_t mockMidiConfig=JOVI_MIDI_DEFAULT;static unsigned mockMidiIdle=1;
extern "C" void rtal_host_midi_init(uint32_t c){mockMidiConfig=c;}
extern "C" uint32_t rtal_host_midi_config(){return mockMidiConfig;}
extern "C" unsigned rtal_host_midi_armed(){return 0;}
static uint64_t mockMap=(uint64_t)127|((uint64_t)127<<12)|((uint64_t)127<<24)|((uint64_t)127<<36)|((uint64_t)127<<48);
extern "C" unsigned rtal_host_learn_get(unsigned p){return (mockMap>>(12*p))&4095;}
extern "C" uint64_t rtal_host_learn_pack(){return mockMap;}
extern "C" int rtal_host_learn_restore(uint64_t v){if(!jovi_learn_pack_valid(v))return 0;mockMap=v;return 1;}
extern "C" unsigned rtal_host_midi_idle(){return mockMidiIdle;}
void rtal_midi_io_begin(){} void rtal_midi_io_start(){} void rtal_midi_io_poll(){} void rtal_midi_io_stats(){} uint32_t rtal_midi_io_last_input(){return 0;}
extern "C" int rtal_host_start(){assert(mockSdBegun);return 0;}
extern "C" int rtal_host_report(char*){return 0;}
extern "C" void rtal_host_command(const char*){}
extern "C" int rtal_host_panel_enable(){return 1;}
extern "C" int rtal_host_panel_read(rtal_panel_frame_t*){return 0;}
extern "C" int rtal_host_panel_send(rtal_panel_event_t){return 1;}
extern "C" const char*rtal_setup_name(unsigned){return "MOCK";}
extern "C" int rtal_memory_prepare(){return 1;}
extern "C" uint32_t rtal_memory_bytes(){return 60552;}
extern "C" uint32_t rtal_memory_internal_bytes(){return 19576;}
extern "C" uint32_t rtal_memory_psram_bytes(){return 40976;}
int main(){
    // Real setup()/loop() with mocked board, host and Preferences methods.
    Preferences::stored=2; Preferences::midiStored=jovi_field(JOVI_MIDI_DEFAULT,0,15,2); setup();assert(jovi_base(mockMidiConfig)==2);assert(ready&&editPrefsReady&&rtal_touch_step()==2);
    frame->seq=1;view=3;stepSaveIdle.store(false);
    touchDown(54,165);endTouch();assert(rtal_touch_step()==1);
    mockMillis=1000;loop();mockMillis=10000;loop();assert(Preferences::writes==0);
    stepSaveIdle.store(true);mockMillis=10001;loop();mockMillis=10800;loop();assert(Preferences::writes==0);
    mockMillis=10801;loop();assert(Preferences::writes==1&&Preferences::stored==1&&rtal_touch_step_saved()==1);
    mockMillis=20000;loop();assert(Preferences::writes==1);
    touchDown(411,165);endTouch();assert(rtal_touch_step()==10);mockMillis=20001;loop();
    Preferences::failWrite=true;mockMillis=20801;loop();assert(Preferences::writes==2&&Preferences::stored==1&&!strcmp(stepStatus(),"SAVE ERROR"));
    mockMillis=25800;loop();assert(Preferences::writes==2);Preferences::failWrite=false;mockMillis=25801;loop();assert(Preferences::writes==3&&Preferences::stored==10&&!strcmp(stepStatus(),"SAVED"));
    // Simulate fresh boot from same mock storage, plus missing/failing NVS.
    rtal_touch_step_init(editPrefs.getUChar("edit_step",0),true);assert(rtal_touch_step()==10);
    rtal_touch_step_init(0,true);assert(rtal_touch_step()==RTAL_KNOB_BUTTON_STEPS);
    rtal_touch_step_init(255,true);assert(rtal_touch_step()==RTAL_KNOB_BUTTON_STEPS);
    rtal_touch_step_init(10,false);assert(rtal_touch_step()==RTAL_KNOB_BUTTON_STEPS&&!strcmp(stepStatus(),"RAM ONLY"));
    // Separate MIDI config write, gated by true engine idle; reload validates it.
    mockMidiConfig=jovi_field(mockMidiConfig,4,3,2);mockMidiIdle=0;mockMillis=30000;loop();mockMillis=32000;loop();assert(Preferences::midiWrites==0);
    mockMidiIdle=1;mockMillis=32001;loop();mockMillis=32801;loop();assert(Preferences::midiWrites==1&&Preferences::midiStored==mockMidiConfig);
    jovi_lib_select(23);mockMidiIdle=0;mockMillis=40000;loop();mockMillis=42000;loop();assert(Preferences::sessionWrites==0);
    mockMidiIdle=1;mockMillis=42001;loop();mockMillis=42800;loop();assert(Preferences::sessionWrites==0);mockMillis=42801;loop();assert(Preferences::sessionStored==23&&Preferences::sessionWrites==1);
    jovi_lib_select(143);mockMillis=43000;loop();Preferences::failWrite=true;mockMillis=43800;loop();assert(Preferences::sessionWrites==2&&Preferences::sessionStored==23);Preferences::failWrite=false;mockMillis=48800;loop();assert(Preferences::sessionWrites==3&&Preferences::sessionStored==143);
    mockMap=(mockMap&~UINT64_C(4095))|jovi_learn_code(1,15,49);unsigned oldWrites=Preferences::mapWrites;
    mockMidiIdle=0;mockMillis=50000;loop();mockMillis=52000;loop();assert(Preferences::mapWrites==oldWrites);
    mockMidiIdle=1;mockMillis=52001;loop();mockMillis=52801;loop();assert(Preferences::mapWrites==oldWrites+1&&Preferences::mapStored==mockMap);
    uint64_t saved=mockMap;mockMap=0;assert(rtal_host_learn_restore(editPrefs.getULong64("midi_map",UINT64_MAX))&&mockMap==saved);
    puts("MULTI LEARN NVS MOCK PASS full table persisted after idle and restored");
    puts("BOOT ORDER MOCK PASS splash before SD, SD before host");
    puts("SESSION NVS MOCK PASS idle delay, no premature write, failure retry, last setup ID");
    puts("MIDI STORAGE MOCK PASS restore, non-idle deferral and stable idle save");
    puts("STORAGE MOCK PASS real setup/loop, stored restore, edit selection, playback deferral, idle debounce, no duplicate write, failed write retry, default/RAM fallback; no physical NVS tested");
}
