/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include "../src/rtal_snapshot_policy.h"
int main(void){
    unsigned count=0;
    for(unsigned a=0;a<=600;a++)for(unsigned u=0;u<=7000;u++){
        int r=rtal_snapshot_action(a,u,5804);
        if(a<100)assert(r==RTAL_SNAPSHOT_NONE);
        else if(u<=4954)assert(r==RTAL_SNAPSHOT_CAPTURE);
        else if(a<500)assert(r==RTAL_SNAPSHOT_DEFER);
        else assert(r==RTAL_SNAPSHOT_FORCE);
        count++;
    }
    assert(rtal_snapshot_action(100,0,500)==RTAL_SNAPSHOT_DEFER);
    assert(rtal_snapshot_action((uint32_t)10-(uint32_t)0xffffff9c,4000,5804)==RTAL_SNAPSHOT_CAPTURE);
    printf("SNAPSHOT POLICY PASS %u combinations + low budget and millis wrap\n",count);
}
