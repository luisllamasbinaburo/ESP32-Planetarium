#!/usr/bin/env bash
# Builds the simulator and regenerates docs/images. Needs CMake, a C++17 compiler
# and ImageMagick (`magick`), which builds the GIF.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
SIM="$ROOT/tools/simulator"
OUT="$ROOT/docs/images"

cmake -S "$SIM" -B "$SIM/build" > /dev/null
cmake --build "$SIM/build" --config Release > /dev/null

EXE="$SIM/build/planetarium_sim"
[ -f "$SIM/build/Release/planetarium_sim.exe" ] && EXE="$SIM/build/Release/planetarium_sim.exe"
mkdir -p "$OUT"
"$EXE" "$OUT"

# The simulator writes PNGs uncompressed
for png in "$OUT"/*.png; do magick "$png" -define png:compression-level=9 "$png"; done
ls -la "$OUT"
