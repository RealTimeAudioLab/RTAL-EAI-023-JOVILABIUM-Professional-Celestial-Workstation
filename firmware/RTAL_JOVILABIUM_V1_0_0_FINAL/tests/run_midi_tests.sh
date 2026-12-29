#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
cc -std=c11 -O2 tests/midi_parser.c src/rtal_midi.c -o "$D/parser"; "$D/parser"
cc -std=gnu11 -O2 -ffunction-sections -fdata-sections -Itests/host_mock tests/host_mock/midi_host.c src/rtal_midi.c src/rtal_library.c -Wl,--gc-sections -o "$D/host"; "$D/host"
cc -std=c11 -O2 -c src/rtal_midi.c -o "$D/parser.o"
g++ -std=c++17 -O2 -Itests/ui_mock tests/ui_mock/midi_io.cpp "$D/parser.o" -o "$D/io"; "$D/io"
g++ -std=c++17 -O2 -DRTAL_USB_MIDI=0 -Itests/ui_mock -c src/rtal_midi_io.cpp -o "$D/io_din.o"
cc -std=c11 -O2 -c src/rtal_library.c -o "$D/library.o"
g++ -std=c++17 -O2 -Itests/ui_mock tests/ui_mock/storage.cpp "$D/library.o" -o "$D/storage"; "$D/storage"
bash tests/run_native.sh 1 512 midi
