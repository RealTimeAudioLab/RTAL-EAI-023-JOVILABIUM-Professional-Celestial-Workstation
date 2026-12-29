# JOVILABIUM V1.0.0 FINAL

RealTimeAudioLab · 29.12.2026 · eigenständige elektronische Workstation

[![Sound-Demo](media/DEMO_PREVIEW.webp)](media/RTAL_JOVILABIUM_Sound_Demo.mp4)

**[MP4-Sound-Demo – 2:54](media/RTAL_JOVILABIUM_Sound_Demo.mp4)** · **[ETERNAL ORBIT – MP3, 1:55](media/RTAL_JOVILABIUM_ETERNAL_ORBIT.mp3)**. Originaldateien des Anwenders, unverändert. GitHub kann die Dateien statt eines eingebetteten Players als Download anbieten.

![Gehäuseillustration](images/00_JOVILABIUM_ENCLOSURE.webp)

JOVILABIUM kombiniert fünf synthetisierte Parts, Akkordfolgen, rhythmische Patterns, Arrangements und Raumeffekte mit einer 480 × 272 Pixel großen Touch-Oberfläche. Ein PC ist zum Musizieren nicht erforderlich. Der optionale Desktop-Editor greift auf dieselbe Engine zu.

## Musikalische Möglichkeiten

- 32 Factory-Programme: P00–P14 ursprüngliche Songs, P15–P30 neue eigenständige Kompositionen, P31 BLANK. 128 User-Speicherplätze auf SD. [Katalog und Hörbeispiele](artist_collection/README.md).
- PLAY mit INTENSITY, MOVEMENT, BRIGHTNESS und SPACE; STRINGS, LEAD, BASS, DRUMS, MIX, CHORDS, STEPS, SONG, PARTS, FX SEQ, ECHO. Kontextabhängige Bearbeitung und präzise +/- Schritte 1/2/5/10.
- Sechs Mixer-Fader, Pegelanzeigen, MUTE/SOLO/ALL ON; fünf Part-Pegel per MIDI Learn. DIN und USB MIDI, CC32/PC und externer Tempo-Follower.
- Desktop-Editor mit globaler Programmauswahl, Echtzeit-Mixer, Library, Import/Export und Diagnose; USB CDC, Protokoll 3.

[![Zwölf GUI-Seiten](images/GUI_OVERVIEW.webp)](docs/User_Manual_DE.pdf)

![PC-Editor, früherer Stand](images/14_JOVILABIUM_PC_SOUND_DESIGN_STUDIO.webp)

## Einstieg

Hardware: modifiziertes JC4827W543 (ESP32-S3, 240 MHz, 4 MB Flash, 8 MB OPI PSRAM), NV3041A, GT911, PCM5102A, DIN-MIDI und microSD. 44,1 kHz, 256 Frames, 32-Bit-I2S-Stereo. Vor dem Einschalten [Schaltplan und Reset-Modifikation](schematic/README.md) lesen. Für die Arduino-Kompilierung Core 3.3.11 und Arduino_GFX 1.6.7 verwenden; Huge APP, USB OTG/TinyUSB, CDC on Boot. [Build-Anleitung](schematic/BUILD.md) und [Firmware-README](firmware/RTAL_JOVILABIUM_V1_0_0_FINAL/README.md).

SD sichern, nicht formatieren; [SD-Paket](sdcard_content/README.md). LIB → FACTORY → P30 ETERNAL ORBIT → START. PLAY-Makros und MIX ausprobieren. STOP und Änderungen in einem freien User-Slot speichern. Für den PC-Editor Serial Monitor schließen, START_STUDIO.bat, AUTO/COM und CONNECT wählen. [Handbücher DE/EN (PDF/DOCX)](docs/README.md) · [MIDI-Funktionen XLSX](docs/MIDI_Functions.xlsx).

## Entwicklung und Freigabe

Das Projekt entstand durch die Portierung der Klangerzeugung, Dual-Core-Optimierung, Touch-Entwicklung, SD-Library, MIDI-Anbindung, Mixer, direkte Sequencer-Editoren und die PC-Synchronisation. Die ausführliche [Entwicklungshistorie](DEVELOPMENT.md) dokumentiert die Schritte. RC2 wurde am 29.12.2026 vom Anwender abgenommen. Der vorgelegte Live-Log enthält 126.027 Blöcke, 19 LATE, keine registrierten GAP-, I2S-, Engine- oder Clippingfehler. P30 gespeichert, NVS pending=0. Der ältere strikte Hardwaretest bleibt mit 93/96 PASS dokumentiert; RC2 native 96/96. FINAL übernimmt die musikalische Basis unverändert und schaltet unaufgeforderte serielle Ausgaben ab. Angeforderte PC- und Diagnoseantworten bleiben möglich. Der exakte FINAL-Build muss noch auf dem Zielgerät kompiliert und kurz geprüft werden. Keine vorgefertigte BIN/EXE. [Validierungsbericht](docs/Hardware_Validation_DE.pdf).

## Acknowledgements / Danksagung

Our sincere thanks to **Joakim Eriksson** for his original synthesis, musical arrangement and modular audio-engine work, and for sharing the source under the GNU General Public License v3.0. His work made JOVILABIUM possible. We also thank the contributors whose DSP and infrastructure are documented in the preserved source notices. The adaptation, real-time port, touch interface, library, MIDI integration, desktop workflow, additional compositions and release documentation are RealTimeAudioLab development work. This is an independent adaptation, not an endorsement.

Ein besonderer Dank gilt **Joakim Eriksson** für die ursprüngliche Klangerzeugung, die musikalische Arrangement-Architektur und die Veröffentlichung des Quellcodes. Ohne diese Arbeit wäre JOVILABIUM nicht entstanden. Wir würdigen die weiteren Mitwirkenden in den unveränderten Quellen- und Lizenzhinweisen.

Original source: [Joakim Eriksson — source repository](https://github.com/joakimeriksson/orrery-fm1).

[GNU General Public License v3.0](LICENSE) (GPL-3.0-only) · [Quellen und Lizenzhinweise](CREDITS.md) · [English README](README.md)
