/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RTAL_EM_RATIO_H
#define RTAL_EM_RATIO_H
#include <stdint.h>
/* Exact floor((distance * 32768) / inc), 0 <= distance < inc, inc > 0.
 * Normalize denominator to 17 bits if needed. The approximate quotient
 * differs by at most one: divisor >= 65536, each discarded remainder
 * is < 2^shift, and distance < inc. Correct by exact integer comparison.
 * No 64-bit division. 64-bit products/shift remain for correction. */
static inline __attribute__((always_inline)) uint32_t em_ratio_shift(uint32_t inc)
{
    return inc < 131072u ? 0u : 15u - (uint32_t)__builtin_clz(inc);
}
static inline __attribute__((always_inline)) uint32_t em_ratio_q15(uint32_t distance, uint32_t inc, uint32_t shift, uint32_t divisor)
{
    uint32_t q = ((distance >> shift) << 15) / divisor;
    if (shift) {
        uint64_t target = (uint64_t)distance << 15;
        uint64_t product = (uint64_t)q * inc;
        if (product > target) --q;
        else if (target - product >= inc) ++q;
    }
    return q;
}
#endif
