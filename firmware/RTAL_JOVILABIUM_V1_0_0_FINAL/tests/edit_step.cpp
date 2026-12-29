/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/rtal_edit_step.h"
#include <cassert>
#include <cstdio>
int main(){
    unsigned n=0;
    for(int y=0;y<272;y++)for(int x=0;x<480;x++){
        unsigned expected=0;
        for(unsigned i=0;i<4;i++)if(x>=4+(int)i*119&&x<119+(int)i*119&&y>=151&&y<179)expected=rtal_step_options[i];
        assert(rtal_step_hit(x,y)==expected);n++;
    }
    for(unsigned v=0;v<256;v++)assert(rtal_step_valid(v)==(v>=1&&v<=16));
    RtalStepSave s;
    assert(!s.due(5,5,true,0));assert(!s.due(5,5,true,900));
    assert(!s.due(1,5,false,1000));assert(!s.due(1,5,false,10000));
    assert(!s.due(1,5,true,10001));assert(!s.due(1,5,true,10800));assert(s.due(1,5,true,10801));
    s.attempt(10801);assert(!s.due(1,5,true,15800));assert(s.due(1,5,true,15801));
    s.attempt(15801);assert(!s.due(1,1,true,99999));
    assert(!s.due(2,1,true,100000));assert(!s.due(10,1,true,100400));assert(!s.due(10,1,true,101199));assert(s.due(10,1,true,101200));
    assert(!s.due(0,1,true,999999));assert(!s.due(17,1,true,1000000));
    RtalStepSave wrap;assert(!wrap.due(2,1,true,0xffffff00u));assert(wrap.due(2,1,true,0x220u));
    printf("EDIT STEP PASS %u hitbox coordinates; validation, stopped/idle debounce, no duplicate writes, delayed error retry, rapid changes, timer wrap\n",n);
}
