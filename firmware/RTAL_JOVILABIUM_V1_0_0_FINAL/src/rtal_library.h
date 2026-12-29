/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define JOVI_USERS 128u
#define JOVI_FACTORY 32u
#define JOVI_TOTAL (JOVI_FACTORY+JOVI_USERS)
#define JOVI_BLANK 31u
/* Legacy NVS used 0..15 factory, 16..143 user. Keep RR02 internal ids separately. */
static inline unsigned jovi_legacy_session(unsigned id){return id<15?id:id==15?JOVI_BLANK:id<144?id+16:0;}
#define JOVI_RECORD_BYTES 240u
#define JOVI_LIB_MAGIC 0x314c564au /* JVL1, little endian */
typedef struct { uint32_t magic,generation,slot,present; char name[24]; uint8_t data[JOVI_RECORD_BYTES]; uint32_t crc; } jovi_record;
uint32_t jovi_crc(const void *p,unsigned n);
int jovi_record_valid(const jovi_record *r,unsigned slot);
void jovi_record_seal(jovi_record *r,unsigned slot,unsigned generation,unsigned present);
int jovi_record_newer(uint32_t a,uint32_t b);
/* allocate before audio begins, populate via boot storage only. */
int jovi_lib_init(void);
void jovi_lib_boot_reset(void); /* boot only: discard incomplete scan */
void jovi_lib_boot_record(unsigned slot,const jovi_record *r);
void jovi_lib_ready(int ready);
int jovi_lib_online(void);
unsigned jovi_lib_count(void);
unsigned jovi_lib_revision(void);
int jovi_lib_name(unsigned slot,char name[24]);
/* Audio owner only. One transaction at a time; loop owns I/O, not cache. */
const jovi_record *jovi_lib_get(unsigned slot);
int jovi_lib_submit(unsigned slot,const jovi_record *r,unsigned activate);
int jovi_lib_take(jovi_record *r); /* storage loop */
void jovi_lib_finish(int ok); /* storage loop */
int jovi_lib_commit(unsigned *slot,unsigned *activate); /* audio: 0 pending, 1 saved, -1 error */
unsigned jovi_lib_busy(void);
unsigned jovi_lib_status(void); /* 0 ready, 1 pending, 2 saved, 3 error, 4 refused, 5 loaded */
void jovi_lib_feedback(unsigned status);
void jovi_lib_select(unsigned id); /* selection for recall, 0..159 */
unsigned jovi_lib_selected(void);
unsigned jovi_lib_selection_revision(void);
void jovi_lib_boot_select(unsigned id);
unsigned jovi_lib_boot_id(void);
#ifdef __cplusplus
}
#endif
