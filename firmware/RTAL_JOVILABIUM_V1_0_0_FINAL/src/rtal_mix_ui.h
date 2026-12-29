/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
/* Screen order differs from MIDI part order. All coordinates in actual pixels. */
static const uint8_t rtal_mix_parts[6]={2,0,1,3,4,5};
static inline int rtal_mix_clamp(int v){return v<0?0:v>100?100:v;}
static inline int rtal_mix_fader_value(int y){if(y<=106)return 100;if(y>=158)return 0;return ((158-y)*100+26)/52;}
static inline int rtal_mix_fader_y(unsigned value){return 158-(int)((value>100?100:value)*52+50)/100;}
enum { MIX_HIT_NONE, MIX_HIT_FADER, MIX_HIT_MINUS, MIX_HIT_PLUS, MIX_HIT_MUTE, MIX_HIT_SOLO, MIX_HIT_ALL };
static inline unsigned rtal_mix_hit(int x,int y,unsigned *part){
    if(x<0||x>=480||y<79||y>=220)return MIX_HIT_NONE;
    unsigned col=(unsigned)x/80,local=(unsigned)x%80;*part=rtal_mix_parts[col];
    if(local<3||local>=77)return MIX_HIT_NONE;
    if(y>=103&&y<161&&local<61)return MIX_HIT_FADER;
    if(y>=163&&y<184)return local<39?MIX_HIT_MINUS:local>=41?MIX_HIT_PLUS:MIX_HIT_NONE;
    if(y>=187&&y<216)return *part==5?MIX_HIT_ALL:local<39?MIX_HIT_MUTE:local>=41?MIX_HIT_SOLO:MIX_HIT_NONE;
    return MIX_HIT_NONE;
}
