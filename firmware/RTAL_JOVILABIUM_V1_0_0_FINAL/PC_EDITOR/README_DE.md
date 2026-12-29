# JOVILABIUM V1.0.0 FINAL — Desktop-Editor

Protokoll 3, kompatibel zur RC2-Basis und FINAL. Factory P00–P31, User U000–U127; 20 Katalogseiten. Windows-EXE lokal erstellen, nicht vorkompiliert.

1. Python 3 mit Tkinter und Windows-Launcher `py` installieren. Internet bei Erstinstallation der Bibliotheken erforderlich.
2. Board über natives USB anschließen, Serial Monitor schließen. `START_STUDIO.bat`, AUTO oder COM-Port, CONNECT. Die Engine liefert die tatsächlichen Werte; kein eigenständiger Software-Synthesizer.
3. FACTORY/USER wählt die Suchbank. Programmauswahl lädt direkt und stoppt das Arrangement; PREV/NEXT überspringt leere Slots. REFRESH aktualisiert den Katalog. Externe Programmwechsel werden rückgemeldet.
4. EDITOR, MIXER, LIBRARY, MIDI und DIAGNOSTICS. Fader senden absolute Werte während Ziehen, zusammengefasst und durch Ladegeneration geschützt. PROGRAM/RECALL/CONTEXT: aktuelle Rückmeldung abwarten, neu beginnen; bei TIMEOUT nicht blind wiederholen. Pegelanzeigen nominal 4 Hz.
5. STOP und Noten freigeben vor SAVE/IMPORT/COPY/RENAME/DELETE. Freien Slot nutzen. EXPORT CURRENT exportiert Arbeitsstand; EXPORT USER SLOT gespeicherten Stand. IMPORT prüft JVL1/CRC, schreibt nur in leere Plätze; lädt nicht automatisch. Keine manuelle Umbenennung der A/B-Dateien. Status wird über LIBSTATS verifiziert.
6. `START_PREVIEW.bat` zeigt native Snapshot-Daten ohne Klang. `BUILD_EXE.bat` erzeugt `dist\RTAL_JOVILABIUM_STUDIO_V1_0_0_FINAL.exe`.
7. Optional `VALIDATE_CDC.bat --port COM9` (tatsächlicher Port), bei geschlossenem Editor und Serial Monitor. `--mixer` ändert vorübergehend alle sechs Werte und stellt sie zurück. Abbruch kann temporären Wert hinterlassen. @PCSTATS im selben Lauf prüfen. Keine SD-Schreibanforderung.

Die Firmware ist standardmäßig seriell ruhig; angeforderte Studio- und Diagnosedaten bleiben aktiv. Exakter FINAL-Zieltest und Windows-EXE lokal ausführen. [Lizenz](LICENSE) GPL-3.0-only.
