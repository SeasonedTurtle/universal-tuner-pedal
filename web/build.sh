#!/bin/sh
# Builds web/pedal.html, one self-contained file. Needs clang and wasm-ld.
set -e
cd "$(dirname "$0")"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
clang++ --target=wasm32 -O3 -ffreestanding -fno-exceptions -fno-rtti -mbulk-memory -nostdlib -Ishim \
  -fvisibility=hidden -Wl,--no-entry,--export-dynamic,--allow-undefined -o "$tmp/p.wasm" wasm.cpp
python3 - "$tmp/p.wasm" <<'PY'
import base64, sys
w = base64.b64encode(open(sys.argv[1], "rb").read()).decode()
open("pedal.html", "w").write(open("pedal.src.html").read().replace("%WASM%", w))
PY
echo "built web/pedal.html"
