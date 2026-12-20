#!/bin/bash
# Tests the iPhone library without GameMaker in the iOS simulator:  bash tools/native/run_ios_sim.sh <folder for the results>
# The part after "ON THE MAC" runs there; it builds the library first (SKIP_BUILD=1: not). It uses a simulator of its own, "gc_autotest_sim".
if [ "$(uname)" != Darwin ]; then
    cd "$(dirname "$0")/../.."; O="${1:?folder}"; M=${MAC:-macmini}; rm -rf "$O"; mkdir -p "$O"
    bash tools/sync_mac.sh "SKIP_BUILD=${SKIP_BUILD:-} bash tools/native/run_ios_sim.sh" 2>&1 | grep -v "GMGameplayClips PASS"
    scp -q "$M:/tmp/gmx_gmgameplayclips_ios/out/*" "$O/"
    ssh $M 'rm -rf /tmp/gmx_gmgameplayclips_ios' 2>/dev/null
    "${PYTHON:-python}" tools/check_clips.py "$O" --late 20
    exit
fi
# ON THE MAC
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; W=/tmp/gmx_gmgameplayclips_ios; A=$W/LibraryTest.app; ID=com.kaguva.gmgameplayclips.librarytest
export PATH="$HOME/tools/bin:$PATH"
HEAVY=""; [ -x ~/tools/heavy.sh ] && HEAVY=~/tools/heavy.sh
if [ -z "${IN_SIMLOCK:-}" ]; then
    [ -n "${SKIP_BUILD:-}" ] || $HEAVY bash "$ROOT/tools/mac/gc_ios_lib.sh" || exit 1
    rm -rf $W; mkdir -p $A $W/out
    L=$(ls "$ROOT"/source/GMGameplayClips_gml/extensions/GMGameplayClips/source/out/ios_xcframework/GMGameplayClips.xcframework/*simulator/*.a)
    xcrun -sdk iphonesimulator clang++ -x objective-c++ -fobjc-arc -std=c++20 -O2 -target arm64-apple-ios15.0-simulator "$ROOT/tools/native/library_test.cpp" -x none -Wl,-force_load,"$L" -Wl,-export_dynamic \
        -framework UIKit -framework Foundation -framework OpenGLES -framework AVFoundation -framework AudioToolbox -framework VideoToolbox -framework CoreMedia -framework CoreVideo -framework CoreGraphics -framework QuartzCore \
        -o $A/LibraryTest 2>&1 | grep -E "error|Undefined|referenced|duplicate" | head -20
    [ -f $A/LibraryTest ] || { echo "NOT COMPILED"; exit 1; }
    cat > $A/Info.plist <<P
<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict><key>CFBundleIdentifier</key><string>$ID</string><key>CFBundleExecutable</key><string>LibraryTest</string>
<key>CFBundleName</key><string>LibraryTest</string><key>CFBundleVersion</key><string>1</string><key>CFBundleShortVersionString</key><string>1</string><key>MinimumOSVersion</key><string>15.0</string></dict></plist>
P
    vtool -set-build-version 7 15.0 18.0 -replace -output $A/t $A/LibraryTest && mv $A/t $A/LibraryTest    # iOS 27 wants UIKit scenes from newer programs
    codesign -f -s - $A 2>/dev/null
    if [ -x ~/tools/simlock.sh ]; then IN_SIMLOCK=1 exec ~/tools/simlock.sh bash "$0"; fi
fi
NAME=gc_autotest_sim
find_sim() { xcrun simctl list devices available | grep " $NAME (" | head -1 | sed -E 's/.*\(([0-9A-F-]{36})\).*/\1/'; }
U=$(find_sim)
[ -n "$U" ] || U=$(xcrun simctl create $NAME "$(xcrun simctl list devicetypes | grep -E "^iPhone 17 \(" | sed -E 's/.*\((com\.apple\.[^)]+)\).*/\1/')" "$(xcrun simctl list runtimes | grep -E "^iOS " | grep -v unavailable | tail -1 | sed -E 's/.* - (com\.apple\.[^ ]+).*/\1/')")
xcrun simctl boot $U 2>/dev/null; xcrun simctl bootstatus $U -b >/dev/null 2>&1
xcrun simctl install $U $A || exit 1
xcrun simctl launch --console-pty $U $ID > $W/console.txt 2>&1 & P=$!
for i in $(seq 1 240); do kill -0 $P 2>/dev/null || break; sleep 1; done
D=$(xcrun simctl get_app_container $U $ID data)
cp "$D"/Documents/out/* $W/out/; tail -5 $W/console.txt; cat $W/out/console.log
xcrun simctl uninstall $U $ID; xcrun simctl shutdown $U; kill $P 2>/dev/null
