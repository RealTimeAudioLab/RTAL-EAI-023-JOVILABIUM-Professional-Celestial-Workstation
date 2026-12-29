# JOVILABIUM — development work / Entwicklungsarbeiten

## V0.1A–V0.2A

Port to ESP32-S3; dynamic dual-core resource scheduling and AUTO voice admission. Audio timing 44.1 kHz/256.

**DE:** Portierung, dynamische Dual-Core-Verteilung und AUTO-Ressourcenmanagement; 44,1 kHz/256.

## V0.3A–V0.3B FIX1–FIX7

Touch integration, product identity, Arduino file compatibility, PSRAM/hybrid effects memory, bit-exact echo and string optimizations, deadline-aware snapshots and precision editing.

**DE:** Touch, Produktidentität, Arduino-Kompatibilität, PSRAM/Hybrid-FX, bitgenaue Echo-/String-Optimierung, Snapshot-Zeitbudget und präzise Bearbeitung.

## V0.3C FIX1–FIX3

Responsive GT911 polling separate from GUI, bounded input queue, partial paint; NVS edit increment 1/2/5/10 and true value units.

**DE:** Separate GT911-Abfrage, begrenzte Queue, Teilbild-Updates, Schrittweite 1/2/5/10 in echten Werteinheiten mit NVS.

## V0.4A FIX1

DIN/USB MIDI, five consecutive part channels, source-specific ownership, clock follower, prefiltering and bounded service with dynamic capacity.

**DE:** DIN/USB-MIDI, fünf Part-Kanäle, quellgetrennte Notenverwaltung, Tempo-Follower und begrenzte Eingabeverarbeitung.

## V0.5A FIX1

16 factory / 128 user slots at that stage, CRC and alternating generation storage, fast directory index and last-slot recall; documented startup ~2.6 s.

**DE:** Damals 16 Factory/128 User, CRC, alternierende Generationen, schneller SD-Index, Recall; Start um 2,6 s dokumentiert.

## V0.6A

Five parts plus master, actual peak meters, mute, solo, all on, five simultaneous CC learn bindings.

**DE:** Fünf Parts plus Master, echte Peak-Meter, Mute/Solo/All On, fünf gleichzeitige CC-Learn-Zuordnungen.

## V0.7A FIX1

Direct chord, step, song and FX grids; exact engine mappings and Arduino uint32_t pointer fix.

**DE:** Direkte Akkord-, Step-, Song- und FX-Raster, exakte Engine-Zuordnung und Pointer-Typ-Korrektur.

## V0.7B FIX1

Dark professional touch layout, proportional antialiased glyphs, header redesign, fixed RGB565; hardware benchmark 48/48.

**DE:** Professionelle dunkle GUI, geglättete Schrift, Header-Neugestaltung, RGB565 fest; Hardware 48/48.

## V0.8A FIX1–FIX2

Uniform TFT preset size, connected desktop editor; global program selector, live absolute mixer commands and generation-aware validation. Context-dependent edits retain strict protection.

**DE:** Einheitliche Programmnamen, PC-Editor, globale Auswahl, absolute Echtzeit-Mixerbefehle mit Ladegeneration; kontextabhängige Edits bleiben geschützt.

## V0.9A

Automated validation and restoration, cache integrity, optional CDC probe. Actual 93/96 strict hardware PASS, three P06 timing-only fails.

**DE:** Automatisierte Validierung und Wiederherstellung, Cache-Prüfung, CDC-Prüfer. Hardware 93/96, drei P06-Timing-FAIL.

## V1.0.0 RC1

Consolidated release, bilingual documentation, schematics, photos, source audit. Boot and P14 last-slot recall confirmed.

**DE:** Konsolidierung, zweisprachige Doku, Schaltplan, Fotos, Quellenprüfung; Start und P14-Recall bestätigt.

## V1.0.0 RC2

32 factory slots, 16 new compositions; original P00–P14 and moved P31 template preserved. Protocol 3 and legacy session-ID mapping. Native 96/96; owner musical acceptance.

**DE:** 32 Factory, 16 neue Songs; P00–P14 und BLANK P31 erhalten. Protokoll 3 und Session-ID-Migration. Nativ 96/96; Anwenderabnahme.

## V1.0.0 FINAL

Accepted RC2 sound and program data; quiet application serial logging, full bilingual product docs, media, MIDI table and SD content. Final target smoke test remains.

**DE:** Abgenommene RC2-Klangbasis und Programmdaten; serielle Hintergrundausgaben aus, vollständige DE/EN-Doku, Medien, MIDI-Tabelle und SD-Paket. FINAL-Kurztest offen.

## Design decisions

One audio owner calls the engine; dynamic jobs on the other core preserve headroom. The real-time loop never writes SD. GUI and desktop use readback snapshots; absolute faders are protected against stale recall, while selection-dependent sequence edits require the full context. User data is CRC-checked and stored in alternating generations. The original strict timing limit remains 5,804 µs. A logged overrun is not automatically an audible defect. No arbitrary polyphony reduction was made to turn timing-only FAIL into PASS.

[Validation reports](docs/validation/README.md) · [Firmware readme](firmware/RTAL_JOVILABIUM_V1_0_0_FINAL/README.md) · [Credits](CREDITS.md)
