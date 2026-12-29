/* SPDX-License-Identifier: GPL-3.0-only */
#include "rtal_library.h"
#include <stdatomic.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#if defined(ESP_PLATFORM) || defined(ARDUINO_ARCH_ESP32)
#include <esp_heap_caps.h>
#endif
_Static_assert(sizeof(jovi_record)==284,"JVL1 layout");
typedef struct { jovi_record rows[JOVI_USERS]; atomic_uint names[JOVI_USERS][6]; atomic_uint name_seq[JOVI_USERS]; } lib_cache;
static lib_cache *cache;
static atomic_uint online,revision,count,busy,status,selected,boot_id,selection_revision;
static jovi_record job;
static unsigned job_activate;
/* state: 0 free, 1 published, 2 loop writing, 3 success, 4 failure. */
uint32_t jovi_crc(const void *p,unsigned n){const uint8_t *b=p;uint32_t c=~0u;while(n--){c^=*b++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u & (0u-(c&1u)));}return ~c;}
int jovi_record_valid(const jovi_record *r,unsigned slot){if(slot>=JOVI_USERS||r->magic!=JOVI_LIB_MAGIC||r->slot!=slot||r->present>1||!r->generation||r->crc!=jovi_crc(r,offsetof(jovi_record,crc)))return 0;if(!r->present)return 1;if(!r->name[0]||r->name[23])return 0;for(unsigned i=0;r->name[i];i++)if((unsigned char)r->name[i]<32||(unsigned char)r->name[i]>126)return 0;return r->data[0]=='R'&&r->data[1]=='R'&&r->data[2]=='0'&&r->data[3]=='2';}
void jovi_record_seal(jovi_record*r,unsigned slot,unsigned generation,unsigned present){r->magic=JOVI_LIB_MAGIC;r->slot=slot;r->generation=generation?generation:1;r->present=!!present;r->name[23]=0;r->crc=jovi_crc(r,offsetof(jovi_record,crc));}
int jovi_record_newer(uint32_t a,uint32_t b){return a!=b&&(uint32_t)(a-b)<0x80000000u;}
int jovi_lib_init(void){if(cache)return 1;
#if defined(ESP_PLATFORM) || defined(ARDUINO_ARCH_ESP32)
cache=heap_caps_calloc(1,sizeof *cache,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#else
cache=calloc(1,sizeof *cache);
#endif
return cache!=NULL;}
static void publish(unsigned slot,const jovi_record*r){unsigned was=cache->rows[slot].present;cache->rows[slot]=*r;char name[24]={0};if(r->present)memcpy(name,r->name,24);unsigned seq=atomic_load(&cache->name_seq[slot]);atomic_store(&cache->name_seq[slot],seq+1);for(unsigned i=0;i<6;i++){uint32_t w;memcpy(&w,name+4*i,4);atomic_store(&cache->names[slot][i],w);}atomic_store(&cache->name_seq[slot],seq+2);if(was!=r->present){if(r->present)atomic_fetch_add(&count,1);else atomic_fetch_sub(&count,1);}atomic_fetch_add(&revision,1);}
void jovi_lib_boot_reset(void){if(cache){jovi_record empty={0};for(unsigned i=0;i<JOVI_USERS;i++)if(cache->rows[i].generation)publish(i,&empty);}jovi_lib_ready(0);}
void jovi_lib_boot_record(unsigned slot,const jovi_record*r){if(cache&&jovi_record_valid(r,slot)&&(!cache->rows[slot].generation||jovi_record_newer(r->generation,cache->rows[slot].generation)))publish(slot,r);}
void jovi_lib_ready(int r){atomic_store(&online,r&&cache);atomic_fetch_add(&revision,1);}
int jovi_lib_online(void){return atomic_load(&online);}
unsigned jovi_lib_count(void){return atomic_load(&count);}
unsigned jovi_lib_revision(void){return atomic_load(&revision);}
int jovi_lib_name(unsigned slot,char name[24]){memset(name,0,24);if(!cache||slot>=JOVI_USERS)return 0;for(unsigned tries=0;tries<3;tries++){unsigned seq=atomic_load(&cache->name_seq[slot]);if(seq&1u)continue;for(unsigned i=0;i<6;i++){uint32_t w=atomic_load(&cache->names[slot][i]);memcpy(name+4*i,&w,4);}if(seq==atomic_load(&cache->name_seq[slot])){name[23]=0;return name[0]!=0;}}memset(name,0,24);return 0;}
const jovi_record*jovi_lib_get(unsigned slot){return cache&&slot<JOVI_USERS&&cache->rows[slot].present?&cache->rows[slot]:NULL;}
int jovi_lib_submit(unsigned slot,const jovi_record*r,unsigned activate){if(!jovi_lib_online()||slot>=JOVI_USERS||atomic_load(&busy))return 0;job=*r;uint32_t g=cache->rows[slot].generation+1u;if(!g)g=2; /* keep alternating file parity on wrap */jovi_record_seal(&job,slot,g,r->present);if(!jovi_record_valid(&job,slot))return 0;job_activate=activate;atomic_store(&status,1);atomic_store(&busy,1);atomic_fetch_add(&revision,1);return 1;}
int jovi_lib_take(jovi_record*r){unsigned s=1;if(!atomic_compare_exchange_strong(&busy,&s,2))return 0;*r=job;return 1;}
void jovi_lib_finish(int ok){atomic_store(&busy,ok?3:4);}
int jovi_lib_commit(unsigned*slot,unsigned*activate){unsigned s=atomic_load(&busy);if(s<3)return 0;*slot=job.slot;*activate=job_activate;if(s==3)publish(job.slot,&job);atomic_store(&status,s==3?2:3);atomic_store(&busy,0);atomic_fetch_add(&revision,1);return s==3?1:-1;}
unsigned jovi_lib_busy(void){return atomic_load(&busy);}
unsigned jovi_lib_status(void){return atomic_load(&status);}
void jovi_lib_feedback(unsigned v){if(!jovi_lib_busy()){atomic_store(&status,v);atomic_fetch_add(&revision,1);}}
void jovi_lib_select(unsigned id){if(id<JOVI_TOTAL){atomic_store(&selected,id);atomic_fetch_add(&selection_revision,1);}}
unsigned jovi_lib_selection_revision(void){return atomic_load(&selection_revision);}
unsigned jovi_lib_selected(void){return atomic_load(&selected);}
void jovi_lib_boot_select(unsigned id){atomic_store(&boot_id,id<JOVI_TOTAL?id:0);}
unsigned jovi_lib_boot_id(void){return atomic_load(&boot_id);}
