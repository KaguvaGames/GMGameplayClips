#!/bin/bash
# Builds iOSSourceFromMac/GMGameplayClips.zip (xcframework: device arm64, simulator arm64 + x86_64) on a Mac:
#     bash tools/mac/gc_ios_lib.sh
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; N=GMGameplayClips; EXT="$ROOT/source/${N}_gml/extensions/$N"; LOG="${TMPDIR:-/tmp}/gc_ios_lib.log"
export PATH="$HOME/tools/bin:$PATH" CMAKE_BUILD_PARALLEL_LEVEL=4
cd "$EXT/source" || exit 1
rm -rf out/ios_xcframework
cmake --preset ios-xcframework-native-release > "$LOG" 2>&1 \
    && cmake --build out/build/ios-xcframework-native-release --config Release --target package_ios_xcframework >> "$LOG" 2>&1 \
    || { echo "XCFRAMEWORK FAILED"; grep -E "error" -A3 "$LOG" | head -60; tail -5 "$LOG"; exit 1; }
grep -E "warning: " "$LOG" | grep "src/" | sort -u | head -10
X="out/ios_xcframework/$N.xcframework"
for a in "$X"/*/lib$N.a; do
    xcrun strip -S -x "$a" 2>/dev/null; xcrun ranlib "$a" 2>/dev/null
    echo "$(basename "$(dirname "$a")"): $(lipo -archs "$a"), $(wc -c < "$a" | tr -d ' ') bytes, iOS $(otool -l "$a" | grep minos | sort -u | awk '{print $2}' | tr '\n' ' ')"
done
mkdir -p "$EXT/iOSSourceFromMac"; rm -f "$EXT/iOSSourceFromMac/$N.zip"
(cd out/ios_xcframework && zip -q -r -y "$EXT/iOSSourceFromMac/$N.zip" "$N.xcframework"); ls -la "$EXT/iOSSourceFromMac" | tail -1 | awk '{print $5}'
