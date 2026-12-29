/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/rtal_pc_protocol.h"
#include <assert.h>
int main(int argc,char**argv){assert(argc==2);FILE*f=fopen(argv[1],"rb");assert(f);static rtal_panel_frame_t s;char line[JOVI_PC_STATE_SIZE];unsigned n=0;while(fread(&s,sizeof s,1,f)==1){s.seq=++n;s.volume=70;s.pc_epoch=1;assert(jovi_pc_state(line,sizeof line,&s));assert(!jovi_pc_state(line,8,&s));assert(jovi_pc_state(line,sizeof line,&s));puts(line);}fclose(f);assert(n==384);return 0;}
