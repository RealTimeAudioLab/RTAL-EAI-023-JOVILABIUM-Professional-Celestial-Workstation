/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "rtal_knob_ui.h"
#include <stdarg.h>
#include <stdio.h>
#define JOVI_PC_STATE_SIZE 4096
static inline void jovi_pc_hex(char *out,const void *ptr,unsigned n){
    static const char digits[]="0123456789ABCDEF";const uint8_t*p=(const uint8_t*)ptr;
    for(unsigned i=0;i<n;i++){out[i*2]=digits[p[i]>>4];out[i*2+1]=digits[p[i]&15];}out[n*2]=0;
}
static inline int jovi_pc_nibble(char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:c>='a'&&c<='f'?c-'a'+10:-1;}
static inline int jovi_pc_unhex(uint8_t*out,const char*s,unsigned n){
    if(strlen(s)!=2*n)return 0;for(unsigned i=0;i<n;i++){int a=jovi_pc_nibble(s[2*i]),b=jovi_pc_nibble(s[2*i+1]);if(a<0||b<0)return 0;out[i]=(uint8_t)(a*16+b);}return 1;
}
/* Bounded serializer; all text is hex so punctuation in names is lossless. */
static inline int jovi_pc_append(char*out,unsigned cap,unsigned *pos,const char*fmt,...){
    if(*pos>=cap)return 0;va_list ap;va_start(ap,fmt);int n=vsnprintf(out+*pos,cap-*pos,fmt,ap);va_end(ap);
    if(n<0||(unsigned)n>=cap-*pos){*pos=cap;return 0;}*pos+=(unsigned)n;return 1;
}
static inline int jovi_pc_state(char*out,unsigned cap,const rtal_panel_frame_t*f){
    unsigned p=0;char name[2*RTAL_PANEL_TEXT+1];jovi_pc_hex(name,f->name,strlen(f->name));
    jovi_pc_append(out,cap,&p,"PCSTATE 3|%lu|%lu|%u|%u|%u|%u|%u|%u|%u|%u|%u|%s|%u|%u|%u",(unsigned long)f->seq,(unsigned long)f->pc_tag,f->setup,f->page,f->tempo,f->running,f->bench,f->pending,f->oct,f->section,f->section_next,name,f->volume,f->mix_mute,f->mix_solo);
    for(unsigned i=0;i<5;i++)jovi_pc_append(out,cap,&p,"|%u",f->mix_level[i]);
    for(unsigned i=0;i<6;i++)jovi_pc_append(out,cap,&p,"|%u",f->mix_peak[i]);
    for(unsigned shift=0;shift<2;shift++)for(unsigned i=0;i<4;i++){rtal_knob_ui_t k=rtal_knob_read(f,i,shift);char value[2*RTAL_PANEL_TEXT+1];jovi_pc_hex(name,k.label,strlen(k.label));jovi_pc_hex(value,k.value,strlen(k.value));jovi_pc_append(out,cap,&p,"|%u,%s,%s",k.enabled,name,value);}
    const rtal_seq_view_t*q=&f->sequence;jovi_pc_append(out,cap,&p,"|%u,%u,%u,%u,%u,%u,%u,%u,%u",q->mode,q->count,q->cursor,q->playing,q->pattern,q->section,q->on,q->flags,q->bars);
    for(unsigned i=0;i<16;i++){jovi_pc_hex(name,q->label[i],strlen(q->label[i]));jovi_pc_append(out,cap,&p,"|%s",name);}
    // Compact original context text for patches, rhythms, and special modes.
    unsigned count=0;for(unsigned i=0;i<f->count&&i<RTAL_PANEL_OPS&&count<8;i++){const rtal_panel_op_t*o=&f->op[i];if(o->text&&o->y>=128&&o->s[0]){jovi_pc_hex(name,o->s,strlen(o->s));jovi_pc_append(out,cap,&p,"|%s",name);count++;}}
    jovi_pc_append(out,cap,&p,"|%lu",(unsigned long)f->pc_epoch);
    return p<cap;
}
