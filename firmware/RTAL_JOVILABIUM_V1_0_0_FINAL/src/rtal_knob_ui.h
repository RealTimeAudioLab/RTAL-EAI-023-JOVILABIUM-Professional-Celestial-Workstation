/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "rtal_panel.h"
#include <stdio.h>
#include <stdlib.h>
/* All rectangles are in display pixels. Four explicit +/- pairs; value area
   supports relative drag in either axis, locked to the original parameter. */
#define RTAL_KNOB_TOP 79
#define RTAL_KNOB_BUTTON_Y 113
#define RTAL_KNOB_BOTTOM 136
#define RTAL_KNOB_WIDTH 120
#define RTAL_KNOB_STEP_PIXELS 5
#define RTAL_KNOB_REPEAT_DELAY 400u
#define RTAL_KNOB_REPEAT_MS 130u
#define RTAL_KNOB_CONTACT_MS 180u
#define RTAL_KNOB_DRAG_MAX 8

typedef struct { char label[RTAL_PANEL_TEXT], value[RTAL_PANEL_TEXT]; uint16_t color,bar_color; uint8_t bar,valid,enabled; } rtal_knob_ui_t;
/* Decode exactly the original draw_knobs primitives. In FX triplets mode
   there are no ordinary knobs; never expose fictitious parameters. */
static inline rtal_knob_ui_t rtal_knob_read(const rtal_panel_frame_t *f,unsigned k,int shift){
    rtal_knob_ui_t d;memset(&d,0,sizeof d);if(k>=4)return d;
    if(shift){
        static const char *const labels[]={"MASTER FILTER","RESONANCE","LEAD PHASER","BOX PHASER"};
        unsigned v[]={f->fx_cut/10u,f->fx_res,f->fx_lead*10u,f->fx_box*10u};
        strcpy(d.label,labels[k]);if(k<2)snprintf(d.value,sizeof d.value,"%u%%",v[k]);
        else snprintf(d.value,sizeof d.value,"%u/10",v[k]/10u);
        d.bar=(uint8_t)(v[k]>100u?100u:v[k]);d.color=0xe73c;d.bar_color=0x34b2;d.valid=d.enabled=1;return d;
    }
    int x=4+59*(int)k;unsigned found=0,bars=0;
    for(unsigned i=0;i<f->count&&i<RTAL_PANEL_OPS;i++){
        const rtal_panel_op_t *o=&f->op[i];
        if(o->text&&o->x==x&&o->w==56){
            if(o->y==56){memcpy(d.label,o->s,sizeof d.label);d.label[sizeof d.label-1]=0;found|=1;}
            if(o->y==78){memcpy(d.value,o->s,sizeof d.value);d.value[sizeof d.value-1]=0;d.color=o->color;found|=2;}
        }else if(!o->text&&o->x==x+2&&o->y==104&&o->h==6){
            if(++bars==2){int w=o->w<0?0:o->w>52?52:o->w;d.bar=(uint8_t)((w*100+26)/52);d.bar_color=o->color;}
        }
    }
    d.valid=found==3;d.enabled=d.valid&&d.label[0]&&!(f->page==2&&!strcmp(d.label,"SWEEP")&&!strcmp(d.value,"--"));return d;
}
/* Return -1 for no hit. A button's central gap is intentionally inactive. */
static inline int rtal_knob_hit(int x,int y,int *direction){
    *direction=0;
    if(x<0||x>=480||y<RTAL_KNOB_TOP||y>=RTAL_KNOB_BOTTOM)return -1;
    int k=x/RTAL_KNOB_WIDTH,local=x%RTAL_KNOB_WIDTH;
    if(local<3||local>=117)return -1;
    if(y>=RTAL_KNOB_BUTTON_Y){if(local<57)*direction=-1;else if(local>=63)*direction=1;else return -1;}
    return k;
}
typedef struct {int x,y,axis;} rtal_knob_drag_t;
static inline void rtal_knob_drag_begin(rtal_knob_drag_t *d,int x,int y){d->x=x;d->y=y;d->axis=0;}
static inline int rtal_knob_drag_delta(rtal_knob_drag_t *d,int x,int y){
    int dx=x-d->x,dy=d->y-y;
    if(!d->axis){if(abs(dx)<RTAL_KNOB_STEP_PIXELS&&abs(dy)<RTAL_KNOB_STEP_PIXELS)return 0;d->axis=abs(dx)>abs(dy)?1:2;}
    int v=(d->axis==1?dx:dy)/RTAL_KNOB_STEP_PIXELS;
    return v>RTAL_KNOB_DRAG_MAX?RTAL_KNOB_DRAG_MAX:v< -RTAL_KNOB_DRAG_MAX?-RTAL_KNOB_DRAG_MAX:v;
}
static inline void rtal_knob_drag_commit(rtal_knob_drag_t *d,int v){if(d->axis==1)d->x+=v*RTAL_KNOB_STEP_PIXELS;else if(d->axis==2)d->y-=v*RTAL_KNOB_STEP_PIXELS;}
/* Compare only a region of the primitive stream, preserving ordering. */
static inline int rtal_knob_region_equal(const rtal_panel_frame_t *a,const rtal_panel_frame_t *b,int lower){
    unsigned i=0,j=0;
    if(a->count>RTAL_PANEL_OPS||b->count>RTAL_PANEL_OPS)return 0;
    for(;;){
        while(i<a->count&&((a->op[i].y>=128)!=!!lower))i++;
        while(j<b->count&&((b->op[j].y>=128)!=!!lower))j++;
        if(i==a->count||j==b->count)return i==a->count&&j==b->count;
        if(memcmp(&a->op[i++],&b->op[j++],sizeof a->op[0]))return 0;
    }
}
