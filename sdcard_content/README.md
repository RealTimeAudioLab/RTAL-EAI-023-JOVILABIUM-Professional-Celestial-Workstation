# JOVILABIUM — SD card files / SD-Karteninhalt

V1.0.0 FINAL · 32 factory + 128 user slots. Factory programs are built into firmware; **no factory data file needs to be copied**. This starter is deliberately empty of active User A/B records to protect existing songs.

## New SD / Neue Karte

Use a compatible FAT32 microSD; back up before formatting any new card. With power off, insert/remove the card. Extract `sdcard_content.zip` from this folder or use the unpacked `RTAL_JOVILABIUM` folder. Copy only `RTAL_JOVILABIUM/` to the card root; it contains USER/ and an ignored README.txt. On boot the firmware indexes actual A/B files and creates missing folders. No placeholder binary is needed. A missing SD leaves all 32 Factory setups available but disables User storage.

## Existing SD / Bestehende Karte

Do not format an existing working card. Back up the entire `RTAL_JOVILABIUM/USER/` including both generations and any tombstones. Keep `U000.A` and `U000.B` together (same for all slots). The record is 284 bytes JVL1 with RR02 payload 240 bytes, slot, generation, name and CRC. The newest valid generation is selected; an interrupted write must not overwrite the previous generation. Never edit binary files or rename slots manually. Session selection is saved in NVS after idle, not a file on SD; unsaved edits/transport do not survive recall.

## Optional imports / Optionale Song-Kopien

The `optional_imports/` folder contains 16 genuine JVL1 artist setups, identical to the already built-in P15–P30. They are provided for editable User copies, **not** preassigned active A/B files. Keep on the PC or removable media. In the desktop editor select LIBRARY, STOP, release held notes, choose a free User destination and IMPORT the desired .jvl; wait for verified status. It will not load automatically. Do not copy these .jvl files directly into USER/ or overwrite existing records. No extra storage files needed for factory playback. The embedded slot is metadata, not overwrite authorization. RC2/FINAL format; older pre-RC2 firmware cannot import the new records. Back up before any downgrade.

## Troubleshooting / Fehlerbehebung

If User slots are not visible: check FAT32, power-off insertion and correct HSPI wiring, then @SDSTATS and @LIBSTATS via explicit CDC or editor diagnostics. A write requires STOP, all notes released, SD ready and no test running. Wait for save confirmation/status before power off. Error or uncertain outcome: REFRESH before retry, keep both generations. Use COPY into a free slot, do not delete the active slot. Restore a backup only with power off, preserving its exact directory structure.

[Download SD package](sdcard_content.zip) · [User manual](../docs/User_Manual_DE.pdf) · [Build guide](../schematic/BUILD.md). These links refer to the full repository; a standalone SD ZIP contains the installation files and instructions only.
