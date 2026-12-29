/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/rtal_knob_ui.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    unsigned hits=0;
    for(int y=0;y<272;y++)for(int x=0;x<480;x++){
        int dir=99,k=rtal_knob_hit(x,y,&dir),l=x%120;
        int valid=y>=79&&y<136&&l>=3&&l<117&&(y<113||l<57||l>=63);
        assert((k>=0)==valid);if(valid){assert(k==x/120);assert(dir==(y<113?0:l<57?-1:1));hits++;}
    }
    rtal_knob_drag_t d;rtal_knob_drag_begin(&d,40,95);
    assert(!rtal_knob_drag_delta(&d,43,94));assert(rtal_knob_drag_delta(&d,70,94)==6);rtal_knob_drag_commit(&d,6);
    assert(rtal_knob_drag_delta(&d,65,150)==-1);rtal_knob_drag_commit(&d,-1);assert(!rtal_knob_drag_delta(&d,65,20));
    rtal_knob_drag_begin(&d,100,98);assert(rtal_knob_drag_delta(&d,101,83)==3);rtal_knob_drag_commit(&d,3);assert(rtal_knob_drag_delta(&d,200,125)==-8);rtal_knob_drag_commit(&d,-8);assert(!rtal_knob_drag_delta(&d,200,125));
    static rtal_panel_frame_t a,b;a.count=b.count=2;a.op[0].y=b.op[0].y=56;a.op[1].y=b.op[1].y=128;
    assert(rtal_knob_region_equal(&a,&b,0)&&rtal_knob_region_equal(&a,&b,1));b.op[0].color=1;assert(!rtal_knob_region_equal(&a,&b,0)&&rtal_knob_region_equal(&a,&b,1));b.op[1].color=2;assert(!rtal_knob_region_equal(&a,&b,1));
    printf("TOUCH GEOMETRY PASS 130560 pixels, %u active parameter pixels; axis lock, delta, commit, cap, region comparison PASS\n",hits);
}
