/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
/* v is saturated Q15, gain 0..100. Exact truncation toward zero, no int64 divide. */
static inline int32_t rtal_pcm_scale(int32_t v,uint32_t gain){
    int32_t product=v*(int32_t)gain;
    /* 65536/100 = 655 + 9/25; both terms and final sum fit int32. */
    return product*655 + (product*9)/25;
}
