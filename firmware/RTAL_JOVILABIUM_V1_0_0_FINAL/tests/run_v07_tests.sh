#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
while IFS= read -r -d '' f; do
  cc -std=gnu11 -O2 -fno-aggressive-loop-optimizations -fno-strict-aliasing -fwrapv -pthread -c "$f" -o "$D/$(echo "$f" | tr / _).o"
done < <(find src -name '*.c' ! -name rtal_host.c -print0)
cc -std=gnu11 -O2 -pthread tests/native.c "$D"/src_*.o -o "$D/native"
for test in sequence panel mixer exactstep midi factorybench; do "$D/native" 1 512 "$test"; done
"$D/native" 1 512
"$D/native" 1 512 library "$D/fixture.bin"
"$D/native" 1 512 bootrestore "$D/fixture.bin"
"$D/native" 1 512 preview "$D/frames.bin"
cc -std=c11 -O2 -c src/rtal_library.c -o "$D/library.o"
g++ -std=c++17 -O2 -Itests/ui_mock tests/ui_mock/test.cpp "$D/library.o" -o "$D/ui"; "$D/ui" "$D/frames.bin" "$D"
cc -std=c11 -O2 tests/sequence_geometry.c -o "$D/geometry"; "$D/geometry"
cc -std=gnu11 -O2 -ffunction-sections -fdata-sections -Itests/host_mock tests/host_mock/midi_host.c src/rtal_midi.c src/rtal_library.c -Wl,--gc-sections -o "$D/host"; "$D/host"
