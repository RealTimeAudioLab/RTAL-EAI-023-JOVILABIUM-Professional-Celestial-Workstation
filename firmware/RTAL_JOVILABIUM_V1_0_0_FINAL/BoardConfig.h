#pragma once
#ifndef RTAL_TOUCH_ENABLE
#define RTAL_TOUCH_ENABLE 1
#endif
// Pin values for the modified JC4827W543 reference board.
#define RTAL_BCLK 16
#define RTAL_LRCK 15
#define RTAL_DOUT 7
#define RTAL_PLATFORM_UI 1
#define RTAL_LCD_CS 45
#define RTAL_LCD_CLK 47
#define RTAL_LCD_D0 21
#define RTAL_LCD_D1 48
#define RTAL_LCD_D2 40
#define RTAL_LCD_D3 39
#define RTAL_LCD_BL 1
#define RTAL_LCD_HZ 32000000
#ifndef RTAL_LCD_HW_RESET_ENABLE
#define RTAL_LCD_HW_RESET_ENABLE 1 // Only for the existing modified RTAL board (GPIO5 via 220 ohm to RSTI).
#endif
#define RTAL_LCD_RESET_GPIO 5
#define RTAL_LCD_RESET_LOW_MS 50
#define RTAL_LCD_RESET_RELEASE_MS 150
#define RTAL_TOUCH_SDA 8
#define RTAL_TOUCH_SCL 4
#define RTAL_TOUCH_INT 3
#define RTAL_TOUCH_RST 38
#define RTAL_TOUCH_FLIP_X 0
#define RTAL_TOUCH_FLIP_Y 0
#define RTAL_TOUCH_SWAP_XY 0

// FIX3: boot-time A/B options, default hybrid memory and GUI deduplication.
#ifndef RTAL_REVERB_INTERNAL
#define RTAL_REVERB_INTERNAL 1
#endif
#ifndef RTAL_GUI_SKIP_UNCHANGED
#define RTAL_GUI_SKIP_UNCHANGED 1
#endif

// LCD colors: fixed standard RGB565, confirmed on target.
#ifndef RTAL_SPLASH_HOLD_MS
#define RTAL_SPLASH_HOLD_MS 700
#endif

// V0.3C FIX2: fallback step size if no valid NVS setting exists.
// SYSTEM > EDIT STEP selects 1/2/5/10 at runtime; drag stays fine.
#ifndef RTAL_KNOB_BUTTON_STEPS
#define RTAL_KNOB_BUTTON_STEPS 5
#endif
#if RTAL_KNOB_BUTTON_STEPS < 1 || RTAL_KNOB_BUTTON_STEPS > 16
#error RTAL_KNOB_BUTTON_STEPS must be 1..16
#endif

// RTAL standard DIN MIDI wiring, 31250 baud, 8N1. Use proper DIN interfaces.
#define RTAL_MIDI_RX 17
#define RTAL_MIDI_TX 18
#ifndef RTAL_USB_MIDI
#define RTAL_USB_MIDI 1
#endif
#ifndef RTAL_MIDI_IO_TASK
#define RTAL_MIDI_IO_TASK 1
#endif
// Separate HSPI microSD for the reference board.
#define RTAL_SD_CS 10
#define RTAL_SD_SCK 12
#define RTAL_SD_MISO 13
#define RTAL_SD_MOSI 11
#define RTAL_SD_HZ 8000000

#ifndef RTAL_SD_ENABLE
#define RTAL_SD_ENABLE 1
#endif

// FINAL: no unsolicited application serial logs. CDC requests and replies stay enabled.
#ifndef RTAL_SERIAL_LOGS
#define RTAL_SERIAL_LOGS 0
#endif
