/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/orrery/effects/effects.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
extern const md_effect_desc_t RTAL_REF_ECHO;
static md_fx_echo_t old,new;
static int32_t in[512],a[512],b[512];
static uint32_t rng=12345;
static uint32_t rnd(void){rng=rng*1664525u+1013904223u;return rng^(rng>>16);}
int main(void){
 const md_effect_desc_t *x=&RTAL_REF_ECHO,*y=&MD_FX_ECHO;
 assert(!x->init(&old,44100)&&!y->init(&new,44100));
 unsigned long frames=0;
 for(unsigned i=0;i<12000;i++){
   if(i%37==0){const unsigned ids[]={MD_ECHO_SYNC,MD_ECHO_TIME,MD_ECHO_FEEDBACK,MD_ECHO_TONE};const int lo[]={0,20,0,0},hi[]={6,1090,100,100};unsigned k=rnd()%4;int v=lo[k]+rnd()%(hi[k]-lo[k]+1);assert(!x->set_param(&old,ids[k],v)&&!y->set_param(&new,ids[k],v));}
   if(i%53==0){uint16_t tempo=(40+rnd()%201)*256u;x->set_tempo(&old,tempo);y->set_tempo(&new,tempo);}
   if(i%1501==0){x->reset(&old);y->reset(&new);}
   unsigned n=1+rnd()%256; for(unsigned j=0;j<2*n;j++)in[j]=i%13==0?0:(int32_t)(rnd()%4194305u)-2097152;
   x->process_wet(&old,in,a,n);y->process_wet(&new,in,b,n);assert(!memcmp(a,b,n*2*sizeof(int32_t)));assert(!memcmp(&old,&new,sizeof old));frames+=n;
 }
 printf("ECHO EXACT PASS spans=12000 frames=%lu stereo output and full state identical\n",frames);
}
