# RC2 validation evidence — 29 December 2026

Base: RC1 Arduino archive SHA256 `998c4a9ab9dd0047eb26030910a96c2bc958cbdefcc07944dae334454c8997ee`. Native/mocked results only; Arduino ESP32 target compilation, Windows EXE, real USB, hardware timing and subjective musical acceptance pending. No new hardware performance claim. The older V0.9A hardware reference is 93/96 strict, with timing failures on P06; RC1 boot and P14 session recall were confirmed by the owner.

- Native factory-recall benchmark: 96/96, 49,152 measured blocks, original strict target budget not measured natively. New BACK cases exercise MAIN/LIFT rather than INTRO. No reported engine errors/clipping.
- Native musical rendering: 16/16 new presets; nine BACK arrangements reached all four sections and looped to INTRO. Seven AMB excerpts rendered, no complete ambient chord-cycle proof. No reported clipping. Excerpts are software-rendered, not recordings from the board.
- 16/16 old RR02 records byte-identical (P00–P14 and former P15 BLANK, now P31). 32 factory/edited roundtrips. Legacy session ID mapping tested in native format suite. No physical NVS migration yet.
- 384 setup/page snapshots, 23,168 touch +/- dispatches, 2,208 sequence grid dispatches. Native/mocked PC: 20 catalog pages, five workspaces, sparse/full user list, 60,000 coalesced mixer updates. Host validation mock 480 case transitions, strict failure and STOP/restore.
- Source audit: 78/80 original engine-subtree files byte-identical; changed: src/orrery/module/orrery_impl.h, src/orrery/module/setups.h. DSP algorithms unchanged; factory setup data, initial arrangement order, mapping, library, UI, benchmark workload and protocol updated.
- The full native 2048-block benchmark has not been rerun for RC2. Physical MIDI, SD write, migration, PC and listening remain separate acceptance checks.

Raw current test output: [RC2_TESTS](RC2_TESTS/). Earlier logs retain their original release context. Subsequent owner approval is documented in FINAL_VALIDATION.md.
