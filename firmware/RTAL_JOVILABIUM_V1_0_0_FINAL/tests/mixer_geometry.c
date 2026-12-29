/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include "../src/rtal_mix_ui.h"
int main(void){
    const unsigned expect_parts[6]={2,0,1,3,4,5};unsigned hits=0,all=0;
    for(int y=0;y<272;y++)for(int x=0;x<480;x++){
        unsigned p=99,actual=rtal_mix_hit(x,y,&p),expected=MIX_HIT_NONE;
        int col=x/80,l=x%80;
        if(y>=103&&y<161&&l>=3&&l<61)expected=MIX_HIT_FADER;
        else if(y>=163&&y<184){if(l>=3&&l<39)expected=MIX_HIT_MINUS;else if(l>=41&&l<77)expected=MIX_HIT_PLUS;}
        else if(y>=187&&y<216&&l>=3&&l<77){if(col==5)expected=MIX_HIT_ALL;else if(l<39)expected=MIX_HIT_MUTE;else if(l>=41)expected=MIX_HIT_SOLO;}
        assert(actual==expected);if(actual){assert(p==expect_parts[col]);hits++;}all++;
    }
    for(int y=-100;y<500;y++){int v=rtal_mix_fader_value(y);assert(v>=0&&v<=100);assert(v>=rtal_mix_fader_value(y+1));}
    for(unsigned v=0;v<=100;v++){int y=rtal_mix_fader_y(v);int delta=rtal_mix_fader_value(y)-(int)v;assert(delta>=-1&&delta<=1);}
    assert(rtal_mix_fader_value(106)==100&&rtal_mix_fader_value(158)==0);
    printf("MIX GEOMETRY PASS %u screen coordinates, %u active pixels, monotonic bounded absolute fader and <=1 unit pixel roundtrip\n",all,hits);
}
