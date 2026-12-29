# JOVILABIUM

**V1.0.0 FINAL · Professional Celestial Workstation**  
RealTimeAudioLab · 29 December 2026 · Open-source embedded electronic music workstation

## Listen & watch

https://github.com/user-attachments/assets/946d965f-e870-4488-bb14-11ead317da9c

[![JOVILABIUM sound demonstration](media/DEMO_PREVIEW.webp)](media/RTAL_JOVILABIUM_Sound_Demo.mp4)

**[Watch the MP4 sound demo](media/RTAL_JOVILABIUM_Sound_Demo.mp4)** · 2:54 · 960 × 540 · stereo

**[Listen to ETERNAL ORBIT — MP3](media/RTAL_JOVILABIUM_ETERNAL_ORBIT.mp3)** · 1:55 · stereo · user-produced song

These are the original owner-supplied media files. GitHub may offer a file preview or download instead of inline playback; open or download the linked media directly. [More 12-second native previews and editable setups](artist_collection/README.md).

[Deutsch](README_DE.md) · [Documentation](docs/README.md) · [MIDI XLSX](docs/MIDI_Functions.xlsx) · [SD preparation](sdcard_content/README.md) · [Hardware](schematic/README.md) · [Development](DEVELOPMENT.md)

![JOVILABIUM enclosure illustration](images/00_JOVILABIUM_ENCLOSURE.webp)

JOVILABIUM is an independent electronic instrument: five synthesized parts, evolving harmonic progressions, context-aware patterns, arrangement sections, spatial effects and a direct touch performance interface. No PC or physical panel buttons are needed to play the workstation. The companion JOVILABIUM desktop editor exposes the same hardware state. The enclosure is a project illustration; GUI images document the earlier hardware-tested interface.

> Release: RC2 was explicitly accepted by the owner on 29 December 2026. FINAL retains its sound and 32-program bank. Default unsolicited serial output is disabled; USB MIDI and on-demand CDC communication are retained. The final renamed build and quiet-log change still need a target smoke test.

## Highlights

- Five synthesized parts: STRINGS, LEAD, BASS, DRUMS and FX BOX; tape echo, reverb and performance macros.
- CELESTIAL 480 × 272 capacitive touch interface, 12 pages, precise edits, context-aware grids and virtual keys.
- Five part faders plus master, actual peak meters, mute, exclusive solo and MIDI learn.
- Chord slots, scene-dependent lead/bass patterns, section/song order and 16-event FX sequencer.
- 32 built-in factory setups and 128 editable SD user slots; session recall, verified A/B storage and `.jvl` exchange.
- DIN/USB MIDI, internal clock output and external tempo following; native USB CDC protocol 3.
- Dynamic dual-core audio engine, 44.1 kHz / 256 frames, 32-bit stereo I2S output.

## Touch interface

![PLAY page, V0.9A hardware photo](images/01_JOVILABIUM_PLAY.webp)

[![All twelve main pages, V0.9A hardware photos](images/GUI_OVERVIEW.webp)](docs/User_Manual_EN.pdf)

| Sound | Performance | Composition |
|---|---|---|
| [STRINGS](images/02_JOVILABIUM_STRINGS.webp) | [PLAY](images/01_JOVILABIUM_PLAY.webp) | [CHORDS](images/07_JOVILABIUM_CHORDS.webp) |
| [LEAD](images/03_JOVILABIUM_LEAD.webp) | [MIX](images/06_JOVILABIUM_MIX.webp) | [STEPS](images/08_JOVILABIUM_STEPS.webp) |
| [BASS](images/04_JOVILABIUM_BASS.webp) | [PARTS](images/10_JOVILABIUM_PARTS.webp) | [SONG](images/09_JOVILABIUM_SONG.webp) |
| [DRUMS](images/05_JOVILABIUM_DRUMS.webp) | [ECHO](images/12_JOVILABIUM_ECHO.webp) | [FX SEQ](images/11_JOVILABIUM_FX_SEQ.webp) |

[SYSTEM](images/13_JOVILABIUM_SYSTEM.webp) · [Startup artwork (V0.9A)](images/15_JOVILABIUM_STARTUP.webp)

## JOVILABIUM desktop editor

![User-supplied Studio screenshot of the technical baseline](images/14_JOVILABIUM_PC_SOUND_DESIGN_STUDIO.webp)

The hardware remains the authority for program and parameter state. Studio provides a global program selector, all 12 engine pages, performance mixer with live fader control, library, MIDI configuration and diagnostics. It is a connected editor, not a standalone software synthesizer. Use the [Studio source and Windows build scripts](firmware/RTAL_JOVILABIUM_V1_0_0_FINAL/PC_EDITOR/). FINAL uses the same protocol 3 as the accepted RC2. Use the FINAL editor; protocol-2 builds are not compatible. A prebuilt Windows EXE is not included.

## Hardware & build

| Component | Reference |
|---|---|
| Board | Modified JC4827W543, ESP32-S3 240 MHz, 4 MB flash, 8 MB OPI PSRAM |
| Display / touch | NV3041A QSPI, 480 × 272 / GT911 |
| Audio | External PCM5102A stereo DAC, GPIO16 BCLK / 15 LRCK / 7 DATA |
| MIDI | DIN UART1 RX17 / TX18 via proper circuits; USB MIDI device |
| Storage | FAT32 microSD; factory content built in |
| Software | Arduino-ESP32 3.3.11, Arduino_GFX 1.6.7, Huge APP, USB OTG + CDC on boot |

[![RTAL schematic V1.0.1](schematic/images/schematic_page_1.webp)](schematic/RTAL_Hardware_Schematic.pdf)

Read [schematics and hardware modification](schematic/README.md), [pinout and safety](schematic/HARDWARE.md) and [build guide](schematic/BUILD.md) before powering the board. GPIO5 reset is for the modified board only. The optional ADC shown in the shared drawing is not used. Verify the optocoupler and power circuits for your actual hardware.

Open [FINAL Arduino sketch](firmware/RTAL_JOVILABIUM_V1_0_0_FINAL/RTAL_JOVILABIUM_V1_0_0_FINAL.ino) from its complete folder. Compile locally; keep SD and NVS data backed up. No prebuilt binary is included. Close the Serial Monitor before opening Studio.

[SD card preparation](sdcard_content/README.md) · [Release notes](RELEASE_NOTES.md) · [GitHub publication checklist](GITHUB_UPLOAD.md)

## Factory library and original compositions

P00–P14 are unchanged, P15–P30 are new RTAL compositions, P31 is the former BLANK. [Catalog and MP3 excerpts](artist_collection/README.md) · [RC2 reference validation](firmware/RTAL_JOVILABIUM_V1_0_0_FINAL/docs/RC2_VALIDATION.md).

## Musical workflow

1. Choose LIB > FACTORY, select P15–P30 for the new compositions or P00–P14 for the original collection. START begins playback. P31 BLANK is the starting point for original arrangements.
2. PLAY macros control energy, movement, brightness and space. Explore STRINGS, LEAD, BASS, DRUMS and PARTS before changing levels in MIX; mute or solo to focus on one instrument.
3. CHORDS changes harmony. STEPS edits 8/12/16-step backing bass patterns or 16-step lead phrases; SONG controls section or phrase order according to scene. FX SEQ adds timed events. ECHO controls the spatial response.
4. Stop, release all notes, copy/save a new version into a free User slot. Factory records cannot be overwritten. With 128 SD User slots there is space for complete arrangements; session recall remembers selection, not unsaved edits.
5. Connect USB to the editor for exact PC readback, setup exchange, MIDI configuration and the six-channel mixer. Live mixer values are coalesced and guarded by recall generation. Program changes from MIDI or TFT are reflected on the PC.

## MIDI and synchronization

| Address | Function |
|---|---|
| Base channel B = 1–12 | LEAD B, BASS B+1, STRINGS B+2, DRUMS B+3, FX B+4 |
| CC32=0 + PC 0–31 | Factory P00–P31 |
| CC32=1 + PC 0–127 | User U000–U127 (occupied slots) |
| CC7 / CC24 | Part level on part channel / master on base channel |
| CC20–23 | INTENSITY, MOVEMENT, BRIGHTNESS, SPACE |
| CC80–85 | Sections, PANIC, transport |
| CC86–90 / 95–99 | Mute / exclusive solo, LEAD/BASS/STRINGS/DRUMS/FX |
| Clock | INT output / EXT DIN or USB tempo following, not phase-locked |

Five independent port/channel/CC learn bindings for part gains. DIN and USB note ownership and bank latch are independent. See complete [MIDI PDF](docs/MIDI_Implementation_EN.pdf), [German PDF](docs/MIDI_Implementation_DE.pdf) and [editable XLSX](docs/MIDI_Functions.xlsx).

## Development and validation

From the initial ESP32-S3 port to the touch workstation, we preserved the underlying synthesis while improving resource management, deterministic GUI input, exact parameter steps, MIDI, transactional storage and bidirectional PC control. The extended bank adds 16 original compositions without sacrificing the 15 earlier setups or the BLANK template. [Detailed development work](DEVELOPMENT.md) · [Changelog](CHANGELOG.md) · [Validation evidence](docs/validation/README.md).

| Actual evidence | Outcome |
|---|---|
| V0.9A hardware strict validation | 93/96 PASS, three P06 timing-only failures; 122,880 measured blocks, five LATE inside test windows |
| RC2 native factory recall | 96/96 PASS, 49,152 blocks; native timing is not ESP32 timing |
| RC2 owner hardware acceptance | 126,027 blocks, 19 LATE (2 LATE_DSP), 0 reported GAP / WRITE_ERR / engine errors / clip / drops |
| RC2 memory | 41,444 B internal, 7,966,100 B PSRAM; largest internal 31,732 B |
| Session | RC1 P14 reboot recall confirmed; RC2 P30 saved and pending=0 |
| FINAL | Source release from approved RC2; logging and identity changes; target smoke test still pending |

Timing overruns are preserved in the reports. No acoustic conclusion follows solely from counters; user acceptance and actual listening guide changes. The explicit `@VALIDATE` sequence (192 cases) remains available; disconnect external MIDI, close editor, stop and release notes, lower monitor gain first. `@STOP` aborts. `RTAL_SERIAL_LOGS=0` turns off unsolicited application logging, **not** USB CDC or diagnostics on request. For verbose logs use `1` in BoardConfig.h and rebuild.

## Documentation and download

All product documents are updated to V1.0.0 FINAL, in English and German, as PDF and editable DOCX. [Full documentation index](docs/README.md) includes user manual, quick start, sound design, desktop editor, installation, MIDI, factory catalog, architecture and validation. [Firmware readme](firmware/RTAL_JOVILABIUM_V1_0_0_FINAL/README.md) explains the exact build settings and serial policy. [SD files and ZIP](sdcard_content/README.md) are ready for a new card; no factory files are needed on the SD card. No precompiled BIN or EXE is included; build locally from source.

## Acknowledgements / Danksagung

Our sincere thanks to **Joakim Eriksson** for his original synthesis, musical arrangement and modular audio-engine work, and for sharing the source under the GNU General Public License v3.0. His work made JOVILABIUM possible. We also thank the contributors whose DSP and infrastructure are documented in the preserved source notices. The adaptation, real-time port, touch interface, library, MIDI integration, desktop workflow, additional compositions and release documentation are RealTimeAudioLab development work. This is an independent adaptation, not an endorsement.

Ein besonderer Dank gilt **Joakim Eriksson** für die ursprüngliche Klangerzeugung, die musikalische Arrangement-Architektur und die Veröffentlichung des Quellcodes. Ohne diese Arbeit wäre JOVILABIUM nicht entstanden. Wir würdigen die weiteren Mitwirkenden in den unveränderten Quellen- und Lizenzhinweisen.

Original source: [Joakim Eriksson — source repository](https://github.com/joakimeriksson/orrery-fm1).

Software: **[GNU General Public License v3.0](LICENSE)** (GPL-3.0-only). [Complete credits and licensing](CREDITS.md). Verify rights to any third-party image assets before publication.
