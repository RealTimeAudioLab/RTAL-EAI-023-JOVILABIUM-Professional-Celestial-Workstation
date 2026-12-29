#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
cc -std=gnu11 -O2 -fwrapv -fno-strict-aliasing tests/em_equivalence.c tests/em_reference_fix4.c src/orrery/engines/em_engine.c -o "$D/em_test"
"$D/em_test"
