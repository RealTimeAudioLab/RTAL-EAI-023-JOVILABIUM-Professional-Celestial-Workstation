/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include <string.h>
/* All data is copied by the audio owner; no UI reads of live engine state. */
enum { SEQ_NONE, SEQ_CHORD, SEQ_LEAD, SEQ_BASS, SEQ_SONG, SEQ_ORDER, SEQ_FX };
enum { SEQ_PICK=0, SEQ_PATTERN=16, SEQ_SECTION=20, SEQ_REST=24, SEQ_TOGGLE=25,
       SEQ_ASSIGN=26, SEQ_LAYER=32, SEQ_BARS=40, SEQ_AUDITION=42, SEQ_FX_OFF=43 };
typedef struct {
    uint8_t mode,count,cursor,playing,pattern,section,on,flags,bars;
    char label[16][12];
} rtal_seq_view_t;
typedef struct {int x,y,w,h;uint8_t action;} rtal_seq_cell_t;
/* Single layout definition for rendering and hit testing. 255 = no action. */
static inline unsigned rtal_seq_cells(const rtal_seq_view_t *s,rtal_seq_cell_t *c){
    unsigned n=0,i;
#define CELL(X,Y,W,H,A) do{rtal_seq_cell_t cell={X,Y,W,H,(uint8_t)(A)};c[n++]=cell;}while(0)
    if(!s->mode||s->count>16)return 0;
    if(s->mode==SEQ_CHORD){
        for(i=0;i<8;i++)CELL(2+(int)(i%4)*120,138+(int)(i/4)*27,116,25,i);
        if(s->bars){CELL(2,193,116,24,SEQ_BARS);CELL(122,193,116,24,SEQ_BARS+1);}
    }else if(s->mode==SEQ_ORDER){
        for(i=0;i<4;i++)CELL(2+(int)i*120,138,116,21,SEQ_SECTION+i);
        for(i=0;i<8;i++)CELL(2+(int)i*60,161,56,29,i);
        for(i=0;i<7;i++)CELL(2+(int)i*60,193,56,24,SEQ_LAYER+i);
        CELL(422,193,56,24,SEQ_TOGGLE);
    }else{
        for(i=0;i<16;i++)CELL(2+(int)(i%8)*60,138+(int)(i/8)*27,56,25,i<s->count?i:255);
        if(s->mode==SEQ_LEAD||s->mode==SEQ_BASS){
            for(i=0;i<4;i++)CELL(2+(int)i*80,193,76,24,SEQ_PATTERN+i);
            CELL(322,193,156,24,SEQ_REST);
        }else if(s->mode==SEQ_SONG){
            for(i=0;i<5;i++)CELL(2+(int)i*80,193,76,24,SEQ_ASSIGN+i);
            CELL(402,193,76,24,SEQ_TOGGLE);
        }else if(s->mode==SEQ_FX){CELL(2,193,236,24,SEQ_AUDITION);CELL(242,193,236,24,SEQ_FX_OFF);}
    }
#undef CELL
    return n;
}
static inline int rtal_seq_hit(const rtal_seq_view_t*s,int x,int y){
    rtal_seq_cell_t c[24];unsigned n=rtal_seq_cells(s,c);
    for(unsigned i=0;i<n;i++)if(x>=c[i].x&&x<c[i].x+c[i].w&&y>=c[i].y&&y<c[i].y+c[i].h)return c[i].action==255?-1:c[i].action;
    return -1;
}
