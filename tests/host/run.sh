#!/usr/bin/env bash
# Host-side tests: firmware logic that runs without hardware, and the release tooling.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT

CXX="${CXX:-g++}"
FLAGS=(-std=c++17 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-variable -Wno-unused-function)
# settings.h uses the firmware's "typedef struct { x = default; } Name;" style, which clang flags
if "$CXX" --version 2>/dev/null | grep -qi clang; then FLAGS+=(-Wno-non-c-typedef-for-linkage); fi

echo "== C++ ($CXX): board table, version compare, settings layout and migration"
"$CXX" "${FLAGS[@]}" -o "$OUT/test_core" "$HERE/test_core.cpp"
"$OUT/test_core"

echo "== Python: OTA manifest generator, pinned GitHub root CAs"
python3 -W ignore -m unittest "$HERE/test_manifest.py" "$HERE/test_certs.py" 2>&1 | tail -n 4
