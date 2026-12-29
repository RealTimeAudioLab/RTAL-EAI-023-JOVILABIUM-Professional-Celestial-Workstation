/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
static inline uint16_t rtal_rgb565(unsigned r,unsigned g,unsigned b){return (uint16_t)(((r&248u)<<8)|((g&252u)<<3)|(b>>3));}
// All logical colours use standard RGB565; transform at the canvas boundary.
static inline uint16_t rtal_color_encode(uint16_t c,unsigned mode){
    if(mode&1u)c=(uint16_t)(((c&0xf800u)>>11)|(c&0x07e0u)|((c&31u)<<11));
    if(mode&2u)c=(uint16_t)((c>>8)|(c<<8));
    return c;
}
#define JOVI_BG 0x0862u
#define JOVI_HEADER 0x10E4u
#define JOVI_PANEL 0x1926u
#define JOVI_EDGE 0x3209u
#define JOVI_WHITE 0xEF7Eu
#define JOVI_GOLD 0xF5CAu
#define JOVI_TEAL 0x3554u
#define JOVI_GREEN 0x23EBu
#define JOVI_RED 0x91C7u
#define JOVI_MUTED 0x9D97u
#define JOVI_GOLD_DARK 0x49C4u
#define JOVI_GOLD_LIGHT 0xFED2u
#define JOVI_DISABLED 0x29A7u
static inline int rtal_celestial_knob_bottom(unsigned page){
    // Dense step/chord/FX/song/parts/drum displays retain their original space.
    switch(page){case 11:return 166;case 0:case 1:case 2:case 5:case 6:return 151;default:return 136;}
}
static inline int rtal_celestial_button_y(unsigned page){int b=rtal_celestial_knob_bottom(page);return b-(b==136?24:b==166?32:30);}
// Match the exact painted rectangles; no invisible hit targets.
static inline int rtal_celestial_hit(unsigned page,int x,int y,int *dir){
    *dir=0;if(x<0||x>=480||y<79||y>=rtal_celestial_knob_bottom(page))return -1;
    int k=x/120,l=x%120;if(l<3||l>=117)return -1;
    if(y>=rtal_celestial_button_y(page)){if(l<57)*dir=-1;else if(l>=63)*dir=1;else return -1;}
    return k;
}
static inline int rtal_celestial_lower_y(unsigned page,int y){int b=rtal_celestial_knob_bottom(page);return b+(y-128)*(220-b)/112;}
