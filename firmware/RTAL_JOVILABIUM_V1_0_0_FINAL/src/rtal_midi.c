/* SPDX-License-Identifier: GPL-3.0-only */
#include "rtal_midi.h"
static int emit(jovi_midi_msg *o,uint32_t us,uint8_t port,uint8_t st,uint8_t a,uint8_t b){*o=(jovi_midi_msg){us,port,st,a,b};return 1;}
int jovi_midi_byte(jovi_midi_parser *p,uint8_t b,uint32_t us,jovi_midi_msg *o){
    if(b>=0xf8)return b==0xf8||b==0xfa||b==0xfb||b==0xfc||b==0xff?emit(o,us,JOVI_DIN,b,0,0):0;
    if(b&128){p->used=0;p->skip=0;if(b>=0xf0){p->status=0;p->sysex=b==0xf0;p->skip=b==0xf2?2:(b==0xf1||b==0xf3);return 0;}p->sysex=0;p->status=b;return 0;}
    if(p->sysex)return 0;if(p->skip){p->skip--;return 0;}if(!p->status)return 0;
    unsigned type=p->status>>4;if(type==12||type==13)return emit(o,us,JOVI_DIN,p->status,b,0);
    if(!p->used){p->a=b;p->used=1;return 0;}p->used=0;return emit(o,us,JOVI_DIN,p->status,p->a,b);
}
int jovi_midi_packet(uint8_t cin,uint8_t st,uint8_t a,uint8_t b,uint32_t us,jovi_midi_msg *o){
    if(cin==15||cin==5){if(st==0xf8||st==0xfa||st==0xfb||st==0xfc||st==0xff)return emit(o,us,JOVI_USB,st,0,0);return 0;}
    if(cin<8||cin>14||st>>4!=cin||a>127||((cin!=12&&cin!=13)&&b>127))return 0;
    return emit(o,us,JOVI_USB,st,a,(cin==12||cin==13)?0:b);
}
unsigned jovi_clock_pulse(jovi_clock *c,uint32_t us){
    uint32_t dt=us-c->last;c->last=us;if(!c->seen){c->seen=1;return 0;}
    if(dt<8000||dt>80000){c->count=0;c->sum=0;return 0;}
    c->sum+=dt;if(++c->count<12)return 0;
    unsigned bpm=(30000000u+c->sum/2)/c->sum;c->count=0;c->sum=0;
    if(bpm<40||bpm>240)return 0;c->bpm=bpm;return bpm;
}
