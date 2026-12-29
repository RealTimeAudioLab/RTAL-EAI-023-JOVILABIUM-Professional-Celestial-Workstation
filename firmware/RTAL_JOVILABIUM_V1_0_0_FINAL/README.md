# JOVILABIUM V1.0.0 FINAL — Firmware

RealTimeAudioLab · GNU General Public License v3.0 (GPL-3.0-only) · 29 December 2026

## Build / Kompilierung

Extract the complete folder and open `RTAL_JOVILABIUM_V1_0_0_FINAL.ino`. Use Arduino-ESP32 3.3.11 and Arduino_GFX 1.6.7; the touch driver is local. No LVGL or external GT911 library. Board options: ESP32S3 Dev Module, CPU 240 MHz, QIO 4 MB flash (verify actual board), 8 MB OPI PSRAM, Huge APP, USB-OTG/TinyUSB, USB CDC On Boot enabled, Core Debug Level None. Use correct USB port. No precompiled binary. Do not erase all flash; back up SD/NVS.

| Signal | GPIO |
|---|---|
| I2S BCLK / WS / DOUT | 16 / 15 / 7 |
| DIN MIDI UART1 RX/TX | 17 / 18 |
| LCD CS / SCK / D0…D3 | 45 / 47 / 21 / 48 / 40 / 39 |
| LCD BL / RSTI | 1 / 5 |
| GT911 SDA / SCL / INT / RESET | 8 / 4 / 3 / 38 |
| SD CS / MOSI / SCK / MISO | 10 / 11 / 12 / 13 |

Reference board is the modified JC4827W543. R25 removed; GPIO5 through 220 Ω to RSTI (R10/C35 retained), open drain LOW 50 ms then release 150 ms. Verify actual PCB before enabling. Never connect DIN directly to GPIO, verify optocoupler and power circuit. Use external PCM5102A, no audio input. 44.1 kHz/256 frames, I2S32 stereo. Audio pin constants are also in src/rtal_host.c; BoardConfig alone does not remap I2S. GPIO41/42 expansion optional, not needed.

## Musical data and migration

32 Factory P00–P31: 15 original setups, 16 additional compositions P15–P30, BLANK P31. Factory data built in. 128 SD User slots in `/RTAL_JOVILABIUM/USER/`, alternating Uxxx.A/B with JVL1/CRC32. Firmware creates folder automatically. Preserve both generations and NVS. User public IDs 32–159; old `last_setup` migrated via `last_setup_v2`. The old internal BLANK index 15 is retained. RC2/FINAL records are compatible; earlier firmware cannot interpret new artist setups. MIDI CC32=0 PC0–31; CC32=1 PC0–127. Bank latch independent per port. Five consecutive part channels starting from B=1–12. See full repository MIDI chart.

## Quiet serial / Serielle Ausgaben aus

`RTAL_SERIAL_LOGS=0` in BoardConfig.h is the FINAL default. Unsolicited application boot, session, SD, local UI and engine messages are suppressed. The report queue is drained; boot READY bookkeeping, SD/NVS commits and all counters continue. USB CDC remains enabled for protocol 3 and on-demand requests. `@HELLO`, `@DIAG`, `@SDSTATS`, `@PCSTATS` and other explicit commands respond at 115200 baud/Newline. Tests print only when requested. A validation abort on TFT still reports the requested test outcome. Platform ROM/bootloader messages may still be visible. Set `RTAL_SERIAL_LOGS=1` and rebuild for verbose application messages. Never disable CDC On Boot if using the PC editor. Close Serial Monitor before CONNECT.

## Local checks

Start and check audio/TFT/SD; verify last-slot recall. Connect the matching [desktop editor](PC_EDITOR/README_DE.md). @VALIDATE QUICK (96 cases), @VALIDATE LONG (96), @VALIDATE (192), @STOP abort. Stop playback, release notes, disconnect external MIDI, lower external monitor gain before tests. @MODE 1, @RESETSTATS, @VALIDATE QUICK. Read @VALIDATE STATUS and @DIAG. No timing threshold was changed. [Final validation](docs/FINAL_VALIDATION.md) records accepted RC2 evidence and current limitations; [RC2 native report](docs/RC2_VALIDATION.md) remains historical. `tests/run_native.sh` and host mock are included. No target compiler or Windows EXE build ran here; verify the exact FINAL firmware on your hardware.

## Deutsch

Vollständigen Sketchordner entpacken und gleichnamige INO öffnen. Bewährte Board-Einstellungen verwenden, SD und NVS nicht löschen. Die Factory-Bank ist im Flash, User-Setups werden mit zwei Generationen und CRC auf SD abgelegt. Das letzte gespeicherte Programm wird bei Neustart geladen; ungespeicherte Bearbeitungen nicht. Die FINAL-Version verwendet die abgenommene RC2-Klangbasis und Protokoll 3. Unaufgeforderte serielle Ausgaben sind deaktiviert; PC-Kommunikation und angeforderte Diagnosen bleiben verfügbar. Boot, USB-CDC, MIDI, SD, Sound und Session nach Update gezielt prüfen. Vollständige Dokumentation im GitHub-Paket.

## Thanks

Special thanks to Joakim Eriksson for the original synthesis and arrangement architecture and his open-source contribution: https://github.com/joakimeriksson/orrery-fm1. Original source notices and licenses are preserved. [GNU General Public License v3.0](LICENSE) · [Source attribution](src/orrery/LICENSING.md).
