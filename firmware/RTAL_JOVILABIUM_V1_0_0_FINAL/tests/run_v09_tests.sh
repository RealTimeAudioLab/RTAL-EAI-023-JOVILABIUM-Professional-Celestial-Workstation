#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
while IFS= read -r -d '' f; do
  cc -std=gnu11 -O2 -fno-aggressive-loop-optimizations -fno-strict-aliasing -fwrapv -pthread -c "$f" -o "$D/$(echo "$f" | tr / _).o"
done < <(find src -name '*.c' ! -name rtal_host.c -print0)
cc -std=gnu11 -O2 -pthread tests/native.c "$D"/src_*.o -o "$D/native"
for t in validationrestore panel factorybench midi mixer sequence library pccontext; do "$D/native" 1 512 "$t"; done
"$D/native" 1 512
cc -std=gnu11 -O2 -ffunction-sections -fdata-sections -Itests/host_mock tests/host_mock/midi_host.c src/rtal_midi.c src/rtal_library.c -Wl,--gc-sections -o "$D/host"; "$D/host"
(cd PC_EDITOR; python3 test_validate_cdc.py)
if [[ ${1:-} == --full ]]; then "$D/native" 1 2048 factorybench; fi
