#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
cc -std=gnu11 -O2 -fwrapv -fno-strict-aliasing tests/echo_equivalence.c tests/echo_reference_fix3.c src/orrery/effects/echo.c -o "$D/echo_test"
"$D/echo_test"
