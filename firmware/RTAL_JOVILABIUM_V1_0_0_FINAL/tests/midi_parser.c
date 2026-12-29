/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/rtal_midi.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    jovi_midi_parser p={0};jovi_midi_msg m;
    assert(!jovi_midi_byte(&p,0x90,1,&m));assert(!jovi_midi_byte(&p,60,2,&m));assert(jovi_midi_byte(&p,0xf8,3,&m)&&m.st==0xf8);assert(jovi_midi_byte(&p,100,4,&m)&&m.st==0x90&&m.a==60&&m.b==100);
    assert(!jovi_midi_byte(&p,61,5,&m));assert(jovi_midi_byte(&p,0,6,&m)&&m.st==0x90&&m.a==61&&m.b==0);
    assert(!jovi_midi_byte(&p,0xc0,7,&m));assert(jovi_midi_byte(&p,15,8,&m)&&m.st==0xc0&&m.a==15);assert(jovi_midi_byte(&p,3,9,&m)&&m.a==3);
    assert(!jovi_midi_byte(&p,0xf0,10,&m));assert(!jovi_midi_byte(&p,60,11,&m));assert(jovi_midi_byte(&p,0xfa,12,&m)&&m.st==0xfa);assert(!jovi_midi_byte(&p,0xf7,13,&m));assert(!jovi_midi_byte(&p,60,14,&m));
    assert(!jovi_midi_byte(&p,0xf2,15,&m));assert(!jovi_midi_byte(&p,1,16,&m));assert(!jovi_midi_byte(&p,2,17,&m));assert(!jovi_midi_byte(&p,60,18,&m));
    unsigned n=0;for(unsigned c=0;c<16;c++)for(unsigned t=8;t<=14;t++){unsigned st=(t<<4)|c;assert(jovi_midi_packet(t,st,60,100,1,&m));assert(m.port==1&&m.st==st&&m.a==60&&m.b==((t==12||t==13)?0:100));n++;}assert(!jovi_midi_packet(9,0x80,60,100,0,&m));assert(!jovi_midi_packet(9,0x90,255,1,0,&m));
    for(unsigned bpm=40;bpm<=240;bpm++){jovi_clock c={0};uint32_t t=0xffff0000;unsigned v=0;for(unsigned i=0;i<13;i++){v=jovi_clock_pulse(&c,t);t+=(2500000u+bpm/2)/bpm;}assert(v==bpm);}
    for(unsigned b=0;b<12;b++){uint32_t c=jovi_field(JOVI_MIDI_DEFAULT,0,15,b);assert(jovi_config_valid(c));for(unsigned ch=0;ch<16;ch++)assert(jovi_part(c,ch)==(ch>=b&&ch<b+5?(int)(ch-b):-1));}
    assert(!jovi_config_valid(0xffffffff));assert(jovi_config_valid(JOVI_MIDI_DEFAULT));
    printf("MIDI PARSER PASS running status, real-time interleave, SysEx/system common skip, %u USB channel packets, 201 BPM rates with timer wrap, 192 channel routes\n",n);
}
