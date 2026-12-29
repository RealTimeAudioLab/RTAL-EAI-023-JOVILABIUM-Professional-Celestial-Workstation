/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { JOVI_DIN=0,JOVI_USB=1 };
enum { JOVI_INT=0,JOVI_EXT_DIN=1,JOVI_EXT_USB=2 };
typedef struct { uint32_t us; uint8_t port,st,a,b; } jovi_midi_msg;
typedef struct {uint8_t status,used,a,skip,sysex;} jovi_midi_parser;
int jovi_midi_byte(jovi_midi_parser *p,uint8_t byte,uint32_t us,jovi_midi_msg *out);
int jovi_midi_packet(uint8_t cin,uint8_t st,uint8_t a,uint8_t b,uint32_t us,jovi_midi_msg *out);
typedef struct {uint32_t last,sum;uint8_t count,seen;uint16_t bpm;} jovi_clock;
unsigned jovi_clock_pulse(jovi_clock *c,uint32_t us);
#define JOVI_MIDI_DEFAULT (127u<<9)
static inline unsigned jovi_base(uint32_t c){return c&15u;}
static inline unsigned jovi_clock_mode(uint32_t c){return (c>>4)&3u;}
static inline unsigned jovi_target(uint32_t c){return (c>>6)&7u;}
static inline unsigned jovi_cc(uint32_t c){return (c>>9)&127u;}
static inline unsigned jovi_learn_ch(uint32_t c){return (c>>16)&15u;}
static inline unsigned jovi_learn_port(uint32_t c){return (c>>20)&1u;}
static inline int jovi_config_valid(uint32_t c){return !(c>>21)&&jovi_base(c)<12&&jovi_clock_mode(c)<3&&jovi_target(c)<5&&(jovi_cc(c)<120||jovi_cc(c)==127);}
static inline uint32_t jovi_field(uint32_t c,unsigned shift,unsigned mask,unsigned value){return (c&~(mask<<shift))|((value&mask)<<shift);}
/* One binding per MIDI part, 12 bits: CC[6:0], ch[10:7], port[11].
 * CC127 is the canonical unassigned sentinel. Persist all five in one NVS u64. */
#define JOVI_LEARN_EMPTY 127u
static inline unsigned jovi_learn_code(unsigned port,unsigned ch,unsigned cc){return cc|(ch<<7)|(port<<11);}
static inline int jovi_learn_valid(unsigned code){return code==JOVI_LEARN_EMPTY||(code<4096&&(code&127u)<120&&(code&127u)!=32);}
static inline int jovi_learn_pack_valid(uint64_t pack){
    if(pack>>60)return 0;
    for(unsigned p=0;p<5;p++){unsigned a=(pack>>(12*p))&4095u;if(!jovi_learn_valid(a))return 0;if(a!=JOVI_LEARN_EMPTY)for(unsigned q=0;q<p;q++)if(a==((pack>>(12*q))&4095u))return 0;}
    return 1;
}
static inline uint32_t jovi_learn_mirror(uint32_t c,unsigned code){
    c=jovi_field(c,9,127,code&127u);c=jovi_field(c,16,15,(code>>7)&15u);return jovi_field(c,20,1,code>>11);
}
static inline int jovi_part(uint32_t c,unsigned ch){int p=(int)ch-(int)jovi_base(c);return p>=0&&p<5?p:-1;}
#ifdef __cplusplus
}
#endif
