#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
cc -std=c11 -O2 -c src/rtal_library.c -o "$D/library.o"
cc -std=c11 -O2 tests/library_format.c "$D/library.o" -o "$D/format"; "$D/format"
g++ -std=c++17 -O2 -Itests/ui_mock tests/ui_mock/sd_storage.cpp "$D/library.o" -o "$D/sd"; "$D/sd"; "$D/sd" absent; "$D/sd" empty; "$D/sd" full; "$D/sd" tombstone; "$D/sd" ioerror
bash tests/run_native.sh 1 512 library "$D/fixture.bin"
bash tests/run_native.sh 1 512 bootrestore "$D/fixture.bin"
bash tests/run_native.sh 1 512 factorybench
bash tests/run_native.sh 1 512 preview "$D/frames.bin"
g++ -std=c++17 -O2 -Itests/ui_mock tests/ui_mock/test.cpp "$D/library.o" -o "$D/ui"; "$D/ui" "$D/frames.bin" "$D"
bash tests/run_midi_tests.sh
