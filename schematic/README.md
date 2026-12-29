# Hardware & schematics

RealTimeAudioLab **JOVILABIUM** · modified JC4827W543 / ESP32-S3 · V1.0.0 FINAL (unchanged reference wiring)

## System wiring

[![RTAL system wiring, schematic V1.0.1 page 1](images/schematic_page_1.webp)](RTAL_Hardware_Schematic.pdf)

The reference design uses a PCM5102A stereo DAC, microSD and DIN/USB MIDI. The optional PCM1808 ADC shown in the shared drawing is not used by JOVILABIUM. Verify GPIO allocation and power wiring before assembly.

## MIDI interface

[![RTAL DIN MIDI wiring, schematic V1.0.1 page 2](images/schematic_page_2.webp)](RTAL_Hardware_Schematic.pdf)

The drawing shows alternative input circuits. Check the exact optocoupler's supply and logic specifications and connector pin orientation before wiring. See the project-specific hardware notes for constraints.

## Documents

| Document | Purpose |
|---|---|
| [RTAL Hardware Schematic V1.0.1 (PDF)](RTAL_Hardware_Schematic.pdf) | Original two-page shared wiring reference |
| [JC4827W543 hardware modification — DE (PDF)](RTAL_JC4827W543_HARDWARE_MODIFICATION_DE.pdf) | Display reset and optional GPIO expansion |
| [JC4827W543 hardware modification — EN (PDF)](RTAL_JC4827W543_HARDWARE_MODIFICATION_EN.pdf) | English version of the same platform note |
| [HARDWARE.md](HARDWARE.md) | JOVILABIUM pinout, power, reset and interface notes |
| [BUILD.md](BUILD.md) | Arduino and Studio installation, SD and commissioning |
| [REVIEW.md](REVIEW.md) | Source cross-check, corrections and qualification limits |
| [SHA256SUMS.txt](SHA256SUMS.txt) | Original PDFs' integrity fingerprints |

The three PDFs are the supplied RealTimeAudioLab reference documents, preserved byte-for-byte; the two WebP previews are lossless raster renderings of their respective schematic pages (not redesigned circuits). No new electrical measurements or PCB revision certification were performed. The reference wiring is unchanged for FINAL.
