/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/orrery/engines/em_engine.h"
#include "../src/orrery/engines/em_ratio.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
void em_init_reference(em_t*);
void em_set_patch_reference(em_t*,const em_patch_t*);
void em_note_on_reference(em_t*,uint32_t,uint32_t);
void em_note_off_reference(em_t*,uint32_t);
void em_all_off_reference(em_t*);
void em_render_reference(em_t*,int32_t*,uint32_t);
static uint32_t rng=0x5e1763a9u;
static uint32_t rand32(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void ratio(uint32_t d,uint32_t inc){uint32_t sh=em_ratio_shift(inc);assert(em_ratio_q15(d,inc,sh,inc>>sh)==((uint64_t)d<<15)/inc);}
int main(void){
    unsigned long count=0;
    for(unsigned i=0;i<2000000;i++){
        uint32_t inc=rand32()|1u; uint32_t d=rand32()%inc;
        ratio(d,inc); ratio(inc-1,inc); ratio(0,inc); count+=3;
    }
    for(unsigned b=1;b<32;b++)for(int k=-32;k<=32;k++){
        uint32_t inc=(1u<<b)+(uint32_t)k;if(!inc)continue;
        for(unsigned j=0;j<32768;j+=31){uint32_t d=(uint32_t)(((uint64_t)inc*j)>>15);ratio(d,inc);count++;if(d){ratio(d-1,inc);count++;}if(d+1<inc){ratio(d+1,inc);count++;}}
    }
    printf("RATIO EXACT PASS %lu comparisons\n",count);
    static em_t a,b; em_init(&a);em_init_reference(&b);unsigned long frames=0;
    for(unsigned i=0;i<10000;i++){
        if(i%211==0){em_init(&a);em_init_reference(&b);}
        if(i%17==0){em_patch_t p={rand32()%4,rand32()%101,rand32()%101,rand32()%101,rand32()%101,rand32()%2,rand32()%101,rand32()%101};em_set_patch(&a,&p);em_set_patch_reference(&b,&p);}
        unsigned note=rand32()%128;
        if(i%3==0){em_note_on(&a,note,100);em_note_on_reference(&b,note,100);}else if(i%3==1){em_note_off(&a,note);em_note_off_reference(&b,note);}
        if(i%67==0){em_all_off(&a);em_all_off_reference(&b);}
        unsigned n=1+rand32()%256;int32_t x[512]={0},y[512]={0};
        em_render(&a,x,n);em_render_reference(&b,y,n);assert(!memcmp(x,y,2*n*sizeof *x));assert(!memcmp(&a,&b,sizeof a));frames+=n;
    }
    printf("STRING EXACT PASS 10000 spans, %lu stereo frames; output and full state equal\n",frames);return 0;
}
