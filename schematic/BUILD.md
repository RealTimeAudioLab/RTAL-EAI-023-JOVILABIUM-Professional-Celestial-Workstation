# JOVILABIUM — Build and commissioning

**V1.0.0 FINAL · reference hardware · 29 December 2026**

[Hardware overview](README.md) · [Pinout and safety](HARDWARE.md)

> Before powering or modifying the board, read HARDWARE.md and the linked original PDFs. Use the modified JC4827W543 reference board or verify all connections for your revision.

## 1. Software setup / Software einrichten

- Arduino IDE 2.3.10 (reference in the supplied schematic); Arduino-ESP32 core **3.3.11**.
- Install **GFX Library for Arduino (Arduino_GFX) 1.6.7**. JOVILABIUM uses Arduino_GFX directly and a project-local GT911 implementation using Wire. LVGL, lv_conf.h and TAMC_GT911 are not required for this source version.
- Open [the complete FINAL sketch folder](../firmware/RTAL_JOVILABIUM_V1_0_0_FINAL/), then `RTAL_JOVILABIUM_V1_0_0_FINAL.ino` in Arduino IDE. Keep the entire folder, including original source, tests and licenses. The accepted RC2 bank and program addressing are retained; FINAL target smoke test remains.

## 2. Reference board options / Board-Einstellungen

| Option | Value |
|---|---|
| Target | ESP32S3 Dev Module |
| CPU | 240 MHz |
| Flash | 4 MB on reference board, QIO; verify actual installed flash |
| PSRAM | OPI PSRAM (8 MB reference) |
| Partition | Huge APP |
| USB mode | USB-OTG / TinyUSB (`ARDUINO_USB_MODE=0`) |
| USB CDC On Boot | Enabled |
| Core Debug Level | None (recommended) |
| Upload speed | 921600 (reduce if upload unreliable) |
| Serial monitor | 115200 baud; Newline |

Use the previously working settings and correct COM port. Compile, upload and request @HELLO if needed (quiet logging default). Do not erase all flash or format SD when updating an existing installation. FINAL target compilation and flash must be verified; hardware wiring and synthesis algorithms are unchanged.

## 3. SD and setup library / SD und Programme

Use a compatible FAT32 microSD card; insert/remove with power off. Back up the entire existing `/RTAL_JOVILABIUM/` folder. Firmware creates `/RTAL_JOVILABIUM/USER/` when needed. Factory P00–P31 are built in; no factory SD files need to be installed. User U000–U127 are stored in alternating JVL1 records `U000.A` / `U000.B` etc. Preserve both generations; do not merge or delete them casually. Use only a free test slot for storage tests. NVS retains session selection and configuration; do not erase it routinely. Migration from pre-RC2 versions maps the old last_setup into last_setup_v2; existing User slots stay unchanged.

## 4. PC Sound Design Studio

Use the [FINAL desktop editor source](../firmware/RTAL_JOVILABIUM_V1_0_0_FINAL/PC_EDITOR/) (protocol 3; protocol-3 firmware and editor required). With the Arduino Serial Monitor closed, start `START_STUDIO.bat` from the PC_EDITOR folder or separate Studio package. Python 3/Tkinter and pyserial are required for the source launcher; select AUTO or the actual COM port and CONNECT. `BUILD_EXE.bat` builds a Windows executable locally; no prebuilt EXE is supplied. `VALIDATE_CDC.bat --port COM9` is an optional probe (replace COM9 with actual port). Consult [Studio instructions](../firmware/RTAL_JOVILABIUM_V1_0_0_FINAL/PC_EDITOR/README_DE.md) for the mixer-test precautions. Real CDC behavior is not established by this document review.

## 5. Commissioning checklist / Abnahme

| Test | Expected result |
|---|---|
| Cold/warm boot | Splash, restored setup, responsive LCD without stripes/cross |
| Audio | START or MIDI note triggers appropriate stereo output on a sounding setup |
| Touch | Page navigation, precise edits, mixer and grids respond correctly |
| SD | Mount, user index, load/save using free slots, reload after reboot |
| MIDI | DIN and USB separately; default base-channel part order LEAD, BASS, STRINGS, DRUMS, FX; CC32=0 factory, 1 user, then PC on base channel |
| Clock | Check INT output, EXT DIN/USB and START/STOP/CONTINUE separately |
| Studio | Program selection, mixer edits, real readback in both directions |
| Serial | `@HELLO`, `@BOOTSTATS`, `@UISTATS`, `@SDSTATS`, `@LIBSTATS`, `@MIDISTATS`, `@PCSTATS`, `@DIAG` |

For internal tests, close Studio, disconnect external MIDI, lower external monitor volume, stop and release held notes. Use `@STOP`, `@MODE 1` (AUTO), `@RESETSTATS`, then `@VALIDATE QUICK` (96 cases) or `@VALIDATE` (192 cases). `@VALIDATE STATUS` reports results; `@STOP` aborts. Preserve the actual log. The 256-frame block budget is approximately 5805 µs; the benchmark uses its original strict threshold. See [the detailed validation procedure](../firmware/RTAL_JOVILABIUM_V1_0_0_FINAL/docs/RC2_VALIDATION.md) for the full procedure and limitations. Internal validation does not qualify physical MIDI, SD write, NVS reboot, PC or listening tests. See [review](REVIEW.md) for the actual recorded outcome.

**Deutsch:** Bewährte Board-Einstellungen beibehalten, tatsächliche Flashgröße prüfen, SD- und NVS-Daten sichern. Den gleichnamigen Sketch öffnen und kompilieren. Erst Grundfunktionen, dann externe Schnittstellen getrennt abnehmen. Nicht wegen einzelner LATE-Zähler die Klangqualität als bewiesen oder widerlegt betrachten; Hörtest und technische Diagnose getrennt protokollieren.
