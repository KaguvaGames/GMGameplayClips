#!/bin/bash
# Builds libGMGameplayClips.dylib for both kinds of Mac:  bash tools/mac/gc_dylib.sh [build folder]
set -u
export PATH="$HOME/tools/bin:$PATH"
EXT="$(cd "$(dirname "$0")/../../source/GMGameplayClips_gml/extensions/GMGameplayClips" && pwd)"
B="${1:-/tmp/gmx_gmgameplayclips_dylib}"; mkdir -p "$B"
cmake -G Ninja -S "$EXT/source" -B "$B/b" -DCMAKE_BUILD_TYPE=Release "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 > "$B/log" 2>&1 \
    && cmake --build "$B/b" -j4 >> "$B/log" 2>&1 || { echo "DYLIB BUILD FAILED"; grep -E "error" -A3 "$B/log" | head -60; exit 1; }
grep -E "warning: " "$B/log" | sort -u | head -20
strip -x "$EXT/libGMGameplayClips.dylib" 2>/dev/null; codesign -f -s - "$EXT/libGMGameplayClips.dylib" 2>/dev/null
lipo -info "$EXT/libGMGameplayClips.dylib" | sed 's|.*/||'; ls -la "$EXT/libGMGameplayClips.dylib" | awk '{print $5}'
