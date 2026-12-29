/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
// Menu offers four common displayed-value increments. Preserve existing build-time
// defaults in the original supported range, even if not a menu choice.
static constexpr unsigned rtal_step_options[]={1,2,5,10};
static inline bool rtal_step_valid(unsigned v){return v>=1&&v<=16;}
static inline unsigned rtal_step_hit(int x,int y){
    if(x<4||x>=480||y<151||y>=179)return 0;
    unsigned i=(unsigned)(x-4)/119;
    return i<4&&(x-4)%119<115?rtal_step_options[i]:0;
}
// Arduino loop owns the save timer and NVS writes. No flash writes in GUI,
// audio or worker tasks. Debounce a changed value; retry errors at low rate.
struct RtalStepSave {
    unsigned observed=0;
    uint32_t since=0, lastAttempt=0, idleSince=0;
    bool attempted=false, wasIdle=false;
    bool due(unsigned value,unsigned saved,bool idle,uint32_t now){
        if(value!=observed){observed=value;since=now;attempted=false;}
        if(idle&&!wasIdle)idleSince=now;
        wasIdle=idle;
        return idle&&rtal_step_valid(value)&&value!=saved&&
            (uint32_t)(now-since)>=800&&(uint32_t)(now-idleSince)>=800&&(!attempted||(uint32_t)(now-lastAttempt)>=5000);
    }
    void attempt(uint32_t now){attempted=true;lastAttempt=now;}
};
