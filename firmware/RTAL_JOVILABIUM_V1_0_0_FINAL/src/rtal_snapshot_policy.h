/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
enum { RTAL_SNAPSHOT_NONE, RTAL_SNAPSHOT_CAPTURE, RTAL_SNAPSHOT_DEFER, RTAL_SNAPSHOT_FORCE };
/* Pure timing decision. A forced refresh after 500 ms prevents starvation.
   The 850 us margin includes capture, resource query and timing overhead.
   It is a heuristic, not a deadline guarantee. */
static inline int rtal_snapshot_action(uint32_t age_ms,uint32_t used_us,uint32_t budget_us){
    if(age_ms<100u)return RTAL_SNAPSHOT_NONE;
    if(budget_us>=850u && used_us<=budget_us-850u)return RTAL_SNAPSHOT_CAPTURE;
    if(age_ms>=500u)return RTAL_SNAPSHOT_FORCE;
    return RTAL_SNAPSHOT_DEFER;
}
