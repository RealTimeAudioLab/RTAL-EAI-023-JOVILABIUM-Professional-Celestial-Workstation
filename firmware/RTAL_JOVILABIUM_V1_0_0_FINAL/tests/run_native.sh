#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
while IFS= read -r -d '' f; do
  cc -std=gnu11 -O2 -fno-aggressive-loop-optimizations -fno-strict-aliasing -fwrapv -pthread -c "$f" -o "$D/$(echo "$f" | tr / _).o"
done < <(find src -name '*.c' ! -name rtal_host.c -print0)
cc -std=gnu11 -O2 -pthread tests/native.c "$D"/*.o -o "$D/native"
"$D/native" "$@"
