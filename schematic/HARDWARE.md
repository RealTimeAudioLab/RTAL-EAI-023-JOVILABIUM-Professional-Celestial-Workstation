# JOVILABIUM — Hardware reference

**V1.0.0 FINAL · reference hardware · 29 December 2026**

[Hardware overview](README.md) · [Build and commissioning](BUILD.md)

The reference instrument uses the modified JC4827W543 ESP32-S3 (240 MHz, 4 MB flash, 8 MB OPI PSRAM), NV3041A 480 × 272 LCD and GT911 capacitive touch, with external PCM5102A stereo DAC, microSD and DIN/USB MIDI. This wiring is for JOVILABIUM; compare the actual PCB revision and the supplied [RTAL schematic V1.0.1](RTAL_Hardware_Schematic.pdf) before assembly. The diagram is a shared platform wiring reference, not a complete PCB netlist or a production-certified design.

## Signal assignment / Pinbelegung

| Subsystem | Signals | GPIO / specification |
|---|---|---|
| PCM5102A stereo I2S output | BCK / LCK (WS, LRCK) / DIN | 16 / 15 / 7 |
| I2S timing | Philips stereo, 32-bit slots | 44.1 kHz, 256 frames, no MCLK output |
| DIN MIDI UART1 | RX / TX | 17 / 18; 31,250 baud, 8N1 |
| LCD QSPI | CS / SCK / D0 / D1 / D2 / D3 | 45 / 47 / 21 / 48 / 40 / 39; 32 MHz |
| LCD backlight / hardware reset | BL / RSTI | 1 / 5 (modified board only) |
| GT911 touch (I²C) | SDA / SCL / INT / RST | 8 / 4 / 3 / 38; 100 kHz |
| microSD HSPI | SCK / MISO / MOSI / CS | 12 / 13 / 11 / 10; 8 MHz |
| Native USB | Device | TinyUSB MIDI and CDC serial (Studio/diagnostics) |

Source: exact V0.9A firmware archive, `BoardConfig.h`, `src/rtal_host.c` (I2S constants and setup), `src/rtal_touch.cpp`, `src/rtal_midi_io.cpp`, `src/rtal_sd.cpp`. See [review](REVIEW.md) for traceability. The host currently uses its own numeric audio GPIO constants; changing BoardConfig.h alone is not sufficient to remap the DAC.

## Audio and power / Audio und Versorgung

Page 1 of the original schematic shows the PCM5102A module connected via BCK, DIN and LCK to GPIO16, GPIO7 and GPIO15. Use the actual DAC module's specified supply and strap configuration; the depicted board uses a 5 V VCC connection. Do not feed 5 V into ESP32-S3 signal GPIOs. Verify grounds, power direction and the board's supply arrangement before connecting USB and any external supply; avoid unintended backfeeding. The PCM1808 ADC (and its TBD signal) is **not required or implemented in JOVILABIUM**: the I2S configuration is TX-only, with no DIN/MCLK. Do not connect the optional ADC for this instrument. Native USB provides MIDI device and serial CDC, not USB audio or USB host.

## Display reset / Display-Reset

The project defaults to `RTAL_LCD_HW_RESET_ENABLE=1`, intended only for the existing modified RTAL board. Retain R10 = 10 kΩ to 3.3 V and C35 = 1 µF to GND. Remove R25 to free GPIO5 and connect GPIO5 through 220 Ω to the R10/C35 (RSTI) node. The exact firmware (`src/lcd_reset.h`) sets `OUTPUT_OPEN_DRAIN`, drives LOW for 50 ms, then releases for 150 ms, before `lcd.begin()` in `src/rtal_touch.cpp`. HIGH is release, not push-pull drive. GPIO5 must not serve another purpose. The observed startup faults motivated this modification; their exact internal controller cause was not proven. For unmodified or different-revision boards, do not enable this output without checking the circuit; a different configuration is not qualified here.

Read the detailed, illustrated platform notes: [Deutsch](RTAL_JC4827W543_HARDWARE_MODIFICATION_DE.pdf) / [English](RTAL_JC4827W543_HARDWARE_MODIFICATION_EN.pdf), pp. 2–6. Removing R20–R23 for GPIO41/42 is a separate **optional** expansion, not required by JOVILABIUM.

**Vor dem Umbau:** USB, Versorgung und Akku vollständig trennen, ESD-Schutz verwenden. Platinenrevision, Bauteilaufdruck und elektrische Netze prüfen. Nach Umbau Durchgang, Widerstand und Kurzschlüsse nach GND/3,3 V kontrollieren. Der Umbau ist keine allgemeine Freigabe für andere Boardrevisionen.

## DIN MIDI

Page 2 shows the shared 6N138 input, a PC900 alternative, and the 3.3 V output wiring. The firmware expects RX17/TX18. Use a suitable isolated MIDI IN and verified MIDI OUT circuit; never connect the DIN current loop directly to a GPIO. The two optocoupler circuits are alternatives, not simultaneous connections. The PDF depicts a 3.3 V supply on the optocoupler circuits; check the exact manufacturer's part, supply range, pinout, logic levels, timing and DIN connector orientation against its datasheet before copying. The drawing alone does not establish that all 6N138/PC900 variants operate to specification at 3.3 V. Electrical conformity and signal integrity of these circuits have not been independently measured in this review.

## Commissioning / Inbetriebnahme

Follow [BUILD.md](BUILD.md). Verify cold and warm starts, stereo sound, touch, SD, DIN, USB MIDI and USB CDC separately. If stripes or a cross appear, check the RSTI path, R25, power and signal levels before changing firmware. The V0.9A internal validation is not a substitute for these physical tests. Do not infer universal production qualification from one board.
