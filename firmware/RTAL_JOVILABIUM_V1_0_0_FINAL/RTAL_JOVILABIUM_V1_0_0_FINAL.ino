/* SPDX-License-Identifier: GPL-3.0-only */
#include <Arduino.h>
#include "src/rtal_host.h"
#include "src/orrery_bridge.h"
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <Preferences.h>
#include "src/rtal_edit_step.h"
#include "src/rtal_touch.h"
#include "src/rtal_midi_io.h"
#include "src/rtal_library.h"
#include "src/rtal_sd.h"
#include "src/rtal_pc_protocol.h"
#include "BoardConfig.h"
#include "ProductIdentity.h"
static bool ready=false,guiReady=false;
static Preferences editPrefs;
static bool editPrefsReady=false;
static RtalStepSave stepSave;
static uint32_t lastHostCommand=0;
static uint32_t midiSaved=JOVI_MIDI_DEFAULT,midiObserved=JOVI_MIDI_DEFAULT,midiSince,midiIdleSince,midiAttempt;
static bool midiWasIdle=false,midiAttempted=false;
static uint64_t learnSaved=UINT64_MAX,learnObserved=UINT64_MAX;
static uint32_t learnSince,learnIdleSince,learnAttempt;
static bool learnWasIdle,learnAttempted;
static unsigned sessionSaved,sessionObserved,sessionRevision;
static uint32_t sessionSince,sessionAttempt,sessionIdleSince;
static bool sessionPending,sessionIdle,sessionAttempted;
static void serviceSessionSave(){
  if(!editPrefsReady)return;
  uint32_t now=millis();unsigned rev=jovi_lib_selection_revision();
  if(rev!=sessionRevision){sessionRevision=rev;sessionObserved=jovi_lib_selected();sessionSince=now;sessionPending=sessionObserved!=sessionSaved;sessionAttempted=false;}
  bool idle=(!guiReady||rtal_touch_step_idle())&&rtal_host_midi_idle()&&!jovi_lib_busy();
  if(idle&&!sessionIdle)sessionIdleSince=now;sessionIdle=idle;
  if(sessionPending&&idle&&now-sessionSince>=800&&now-sessionIdleSince>=800&&(!sessionAttempted||now-sessionAttempt>=5000)){
    sessionAttempted=true;sessionAttempt=now;bool ok=editPrefs.putUInt("last_setup_v2",sessionObserved)==4;
    if(ok){sessionSaved=sessionObserved;sessionPending=false;}if(RTAL_SERIAL_LOGS)Serial.printf("SESSION NVS %s ID=%u\n",ok?"SAVED":"ERROR",sessionObserved);
  }
}
static bool storageIdle(uint32_t now){return (!guiReady||rtal_touch_step_idle())&&rtal_host_midi_idle()&&(uint32_t)(now-lastHostCommand)>=800;}
static void serviceMidiSave(){
  if(!editPrefsReady)return;
  uint32_t now=millis(),c=rtal_host_midi_config();bool idle=storageIdle(now);
  if(c!=midiObserved){midiObserved=c;midiSince=now;midiAttempted=false;}
  if(idle&&!midiWasIdle)midiIdleSince=now;midiWasIdle=idle;
  if(idle&&c!=midiSaved&&now-midiSince>=800&&now-midiIdleSince>=800&&(!midiAttempted||now-midiAttempt>=5000)){
    midiAttempt=now;midiAttempted=true;bool ok=editPrefs.putUInt("midi_cfg",c)==4;if(ok)midiSaved=c;
    if(RTAL_SERIAL_LOGS)Serial.printf("MIDI NVS %s CONFIG=%lu\n",ok?"SAVED":"ERROR",(unsigned long)c);
  }
}
static void serviceLearnSave(){
  if(!editPrefsReady)return;
  uint64_t value=rtal_host_learn_pack();if(!jovi_learn_pack_valid(value))return;
  uint32_t now=millis();bool idle=storageIdle(now);
  if(value!=learnObserved){learnObserved=value;learnSince=now;learnAttempted=false;}
  if(idle&&!learnWasIdle)learnIdleSince=now;learnWasIdle=idle;
  if(idle&&value!=learnSaved&&now-learnSince>=800&&now-learnIdleSince>=800&&(!learnAttempted||now-learnAttempt>=5000)){
    learnAttempted=true;learnAttempt=now;bool ok=editPrefs.putULong64("midi_map",value)==8;if(ok)learnSaved=value;
    if(RTAL_SERIAL_LOGS)Serial.printf("MIDI MAP NVS %s\n",ok?"SAVED":"ERROR");
  }
}
static void serviceStepSave(){
  if(!editPrefsReady)return;
  unsigned value=rtal_touch_step(),saved=rtal_touch_step_saved();
  // No need to write the implicit default if no preference exists.
  if(!saved&&value==RTAL_KNOB_BUTTON_STEPS)saved=value;
  uint32_t now=millis();
  if(stepSave.due(value,saved,storageIdle(now),now)){
    stepSave.attempt(now);
    bool ok=editPrefs.putUChar("edit_step",(uint8_t)value)==1;
    rtal_touch_step_result(value,ok);
    if(RTAL_SERIAL_LOGS)Serial.printf("EDIT STEP NVS %s VALUE=%u\n",ok?"SAVED":"ERROR",value);
  }
}
static char input[96];
static unsigned len=0;
static bool overflow=false;
static uint32_t bootStart,bootUsbMs,bootMemMs,bootGuiMs,bootSdMs,bootHostMs,bootSetupMs,bootReadyMs;
static unsigned bootReset;
static bool bootReadySeen;
static void bootStats(){
  Serial.printf("BOOT RESET_REASON=%u UPTIME_MS=%lu USB_MS=%lu MEMORY_NVS_MS=%lu GUI_SPLASH_MS=%lu SD_MS=%lu HOST_TASKS_MS=%lu SETUP_MS=%lu READY_SEEN=%u READY_MS=%lu\n",bootReset,(unsigned long)millis(),(unsigned long)bootUsbMs,(unsigned long)bootMemMs,(unsigned long)bootGuiMs,(unsigned long)bootSdMs,(unsigned long)bootHostMs,(unsigned long)bootSetupMs,(unsigned)bootReadySeen,(unsigned long)bootReadyMs);
  rtal_sd_boot_stats();
}
void setup(){
  bootStart=millis();bootReset=(unsigned)esp_reset_reason();
  Serial.begin(115200);
  rtal_midi_io_begin();
  delay(800);
  bootUsbMs=millis()-bootStart;uint32_t phase=millis();
  if(RTAL_SERIAL_LOGS)Serial.println(RTAL_PRODUCT_BANNER);
  if(RTAL_SERIAL_LOGS)Serial.printf("BOOT START RESET_REASON=%u UPTIME_MS=%lu\n",bootReset,(unsigned long)millis());
  const unsigned caps=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
  if(RTAL_SERIAL_LOGS)Serial.printf("MEM PRE INTERNAL=%u LARGEST=%u PSRAM=%u\n",(unsigned)heap_caps_get_free_size(caps),(unsigned)heap_caps_get_largest_free_block(caps),(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  if(!rtal_memory_prepare()){
    if(RTAL_SERIAL_LOGS)Serial.printf("FATAL PSRAM ALLOC FAILED BYTES=%u; check OPI PSRAM\n",(unsigned)rtal_memory_bytes());
    return;
  }
  if(RTAL_SERIAL_LOGS)Serial.printf("MEM FX_BANK_MIDI_PSRAM=%u FX_INTERNAL=%u REVERB=%s INTERNAL=%u LARGEST=%u PSRAM_FREE=%u\n",(unsigned)rtal_memory_psram_bytes(),(unsigned)rtal_memory_internal_bytes(),rtal_memory_internal_bytes()?"INTERNAL":"PSRAM",(unsigned)heap_caps_get_free_size(caps),(unsigned)heap_caps_get_largest_free_block(caps),(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  editPrefsReady=editPrefs.begin("rtal_jovi",false);
  sessionSaved=editPrefsReady?editPrefs.getUInt("last_setup_v2",jovi_legacy_session(editPrefs.getUInt("last_setup",0))):0;if(sessionSaved>=JOVI_TOTAL)sessionSaved=0;sessionObserved=sessionSaved;jovi_lib_boot_select(sessionSaved);
  midiSaved=editPrefsReady?editPrefs.getUInt("midi_cfg",JOVI_MIDI_DEFAULT):JOVI_MIDI_DEFAULT;
  if(!jovi_config_valid(midiSaved))midiSaved=JOVI_MIDI_DEFAULT;
  rtal_host_midi_init(midiSaved);midiObserved=midiSaved;
  uint64_t storedMap=editPrefsReady?editPrefs.getULong64("midi_map",UINT64_MAX):UINT64_MAX;
  if(rtal_host_learn_restore(storedMap))learnSaved=storedMap;
  learnObserved=rtal_host_learn_pack();learnSince=millis();
  if(RTAL_TOUCH_ENABLE){
    rtal_touch_step_init(editPrefsReady&&editPrefs.isKey("edit_step")?editPrefs.getUChar("edit_step",0):0,editPrefsReady);
  }
  bootMemMs=millis()-phase;phase=millis();
  bool gui=RTAL_TOUCH_ENABLE && rtal_touch_begin();
  bootGuiMs=millis()-phase;phase=millis();
  // Show the splash before SD mount/index; populate cache before starting audio.
  rtal_sd_begin();bootSdMs=millis()-phase;phase=millis();
  int status=rtal_host_start();
  ready=status==0;
  if(ready && gui){guiReady=rtal_touch_start();if(!guiReady)if(RTAL_SERIAL_LOGS)Serial.println("WARN GUI TASK FAILED");}
  if(ready)rtal_midi_io_start();
  if(RTAL_TOUCH_ENABLE && !gui)if(RTAL_SERIAL_LOGS)Serial.println("WARN GUI INIT FAILED; serial audio host remains available");
  bootHostMs=millis()-phase;bootSetupMs=millis()-bootStart;
  if(RTAL_SERIAL_LOGS)Serial.printf("MEM POST INTERNAL=%u LARGEST=%u PSRAM=%u\n",(unsigned)heap_caps_get_free_size(caps),(unsigned)heap_caps_get_largest_free_block(caps),(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  if(!ready)if(RTAL_SERIAL_LOGS)Serial.printf("FATAL HOST START=%d\n",status);
}
// Studio requests read the existing snapshot, never call the DSP from loop().
static rtal_panel_frame_t *pcFrame=nullptr;
static char *pcLine=nullptr;
static bool pcQuery(const char*s){
  if(!strcmp(s,"@PCSTATE")){
    if(!pcFrame)pcFrame=(rtal_panel_frame_t*)heap_caps_calloc(1,sizeof *pcFrame,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!pcLine)pcLine=(char*)heap_caps_malloc(JOVI_PC_STATE_SIZE,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!pcFrame||!pcLine){Serial.println("PCSTATE ERROR MEMORY");return true;}
    rtal_host_panel_read(pcFrame);
    if(pcFrame->seq&&jovi_pc_state(pcLine,JOVI_PC_STATE_SIZE,pcFrame))Serial.println(pcLine);else Serial.println("PCSTATE ERROR WAIT");return true;
  }
  unsigned page;char extra;
  if(sscanf(s,"@PCLIST %u %c",&page,&extra)==1&&page<JOVI_TOTAL/8){
    char line[480]={},name[24],encoded[47];unsigned pos=0;
    jovi_pc_append(line,sizeof line,&pos,"PCLIST %u|%u",page,jovi_lib_online());
    for(unsigned i=page*8;i<page*8+8;i++){if(i<JOVI_FACTORY)snprintf(name,sizeof name,"%s",rtal_setup_name(i));else jovi_lib_name(i-JOVI_FACTORY,name);jovi_pc_hex(encoded,name,strlen(name));jovi_pc_append(line,sizeof line,&pos,"|%s",encoded);}
    if(pos<sizeof line)Serial.println(line);return true;
  }return false;
}
void loop(){
  static char report[RTAL_REPORT_SIZE];
  if(ready)rtal_midi_io_poll();
  for(unsigned n=0;n<12&&rtal_host_report(report);n++){
    if(RTAL_SERIAL_LOGS || bootReadySeen)Serial.println(report);
    if(!bootReadySeen&&!strncmp(report,"READY ",6)){bootReadySeen=true;bootReadyMs=millis()-bootStart;if(RTAL_SERIAL_LOGS)bootStats();}
  }
  while(Serial.available()){
    int c=Serial.read();
    if(c=='\r'||c=='\n'){
      if(overflow)Serial.println("ERROR line too long");
      else if(len){input[len]=0;if(!strcmp(input,"@BOOTSTATS"))bootStats();else if(!ready)Serial.println("HOST NOT READY");else if(pcQuery(input)){}else if(!strcmp(input,"@SDSTATS")){rtal_sd_stats();Serial.printf("SESSION ACTIVE=%u SAVED=%u NVS=%u PENDING=%u\n",jovi_lib_selected(),sessionSaved,editPrefsReady,sessionPending);}else if(!strcmp(input,"@UISTATS"))rtal_touch_stats();else if(!strcmp(input,"@MIDISTATS")){rtal_midi_io_stats();Serial.printf("MIDI STORAGE ACTIVE=%lu SAVED=%lu NVS=%u\n",(unsigned long)rtal_host_midi_config(),(unsigned long)midiSaved,editPrefsReady);Serial.printf("MIDI MAP STORAGE NVS=%u PENDING=%u\n",editPrefsReady,rtal_host_learn_pack()!=learnSaved);rtal_host_command(input);}else {lastHostCommand=millis();rtal_host_command(input);}}
      len=0;overflow=false;
    }else if(c>=32&&c<=126){if(len<sizeof(input)-1)input[len++]=(char)c;else overflow=true;}
  }
  if(ready){if(rtal_host_midi_idle())rtal_sd_service();if(!jovi_lib_busy()){serviceStepSave();serviceMidiSave();serviceLearnSave();serviceSessionSave();}}
  delay(1);
}
