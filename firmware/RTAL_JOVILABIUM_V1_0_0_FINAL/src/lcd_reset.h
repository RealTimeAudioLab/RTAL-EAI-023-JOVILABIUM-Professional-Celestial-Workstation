/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <Arduino.h>
#include "../BoardConfig.h"

// Release HIGH in open-drain mode, never actively drive RSTI high.
// Call once before lcd.begin(), while the backlight is off.
static inline bool rtalLcdHardwareReset() {
#if RTAL_PLATFORM_UI && RTAL_LCD_HW_RESET_ENABLE
    pinMode(RTAL_LCD_RESET_GPIO, OUTPUT_OPEN_DRAIN);
    digitalWrite(RTAL_LCD_RESET_GPIO, LOW);
    delay(RTAL_LCD_RESET_LOW_MS);
    digitalWrite(RTAL_LCD_RESET_GPIO, HIGH);
    delay(RTAL_LCD_RESET_RELEASE_MS);
    return true;
#else
    return false;
#endif
}
