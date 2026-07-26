#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CXX="${CXX:-clang++}"

"$CXX" --target=wasm32 -nostdlib -O2 \
  -fno-exceptions -fno-rtti -fno-unwind-tables -fno-asynchronous-unwind-tables \
  -ffunction-sections -fdata-sections \
  -Wl,--gc-sections \
  -Wl,-z,stack-size=65536 \
  -Wl,--no-entry \
  -Wl,--export-memory \
  -Wl,--initial-memory=262144 \
  -Wl,--max-memory=262144 \
  -Wl,--strip-all \
  "$ROOT/src/banking_wasm.cpp" \
  -o "$ROOT/public/banking.wasm"

echo "Built public/banking.wasm"
