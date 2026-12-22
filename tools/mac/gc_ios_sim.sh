#!/bin/bash
# Builds the GMGameplayClips demo (Autotest config) for the iOS SIMULATOR and runs its full autotest there.
#     bash tools/mac/gc_ios_sim.sh [work folder]
# Never touches a real device: it creates (or reuses) its own small simulator "gameplayclips_small_iphone".
# Steps: GMGameplayClips.xcframework (gc_ios_lib.sh; SKIP_BUILD=1 uses the last one) -> Igor "ios Package" (makes the Xcode project;
# signing is not needed) -> xcodebuild for the simulator without signing -> install, launch, read the log.
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${1:-/tmp/gmx_gmgameplayclips_sim}"
SIM_NAME="gameplayclips_small_iphone"    # few pixels: the simulator draws OpenGL without the graphics card
BUNDLE="com.kaguva.gmgameplayclips"
export PATH="$HOME/tools/bin:$PATH"
RT=$(ls -d /Users/Shared/GameMakerStudio2/Cache/runtimes/runtime-* | sort -V | tail -1)
IGOR="$RT/bin/igor/osx/arm64/Igor"
UF=$(dirname "$(ls -t "$HOME/Library/Application Support/GameMakerStudio2"/*/licence.plist | head -1)")
OUT="$WORK/out"
APP="$WORK/dd/Build/Products/Release-iphonesimulator/GMGameplayClips.app"
if [ -z "${IN_SIMLOCK:-}" ]; then   # the second part runs again from the top, with the lock
rm -rf "$WORK"; mkdir -p "$WORK/proj" "$OUT"

EXT="$ROOT/source/GMGameplayClips_gml/extensions/GMGameplayClips/source"
HEAVY=""; [ -x "$HOME/tools/heavy.sh" ] && HEAVY="$HOME/tools/heavy.sh"
echo "== xcframework"
[ -n "${SKIP_BUILD:-}" ] || $HEAVY bash "$ROOT/tools/mac/gc_ios_lib.sh" || exit 1

echo "== igor ($(basename "$RT"))"
# build a copy of the project, never the repo folder (Igor writes beside it)
cp -R "$ROOT/source/GMGameplayClips_gml/." "$WORK/proj/"
rm -rf "$WORK/proj/extensions/GMGameplayClips/source/out"
(cd "$WORK" && "$IGOR" -j=4 "--project=$WORK/proj/GMGameplayClips.yyp" --config=Autotest "--rp=$RT" "--uf=$UF" \
    "--cache=$WORK/cache" "--temp=$WORK/temp" "--of=$WORK/bin/game.ios" "--tf=$WORK/bin/GMGameplayClips.ipa" -r=VM -- ios Package \
    > "$OUT/igor.log" 2>&1)
XP="$WORK/bin/GMGameplayClips"
[ -d "$XP/GMGameplayClips.xcodeproj" ] || { echo "IGOR MADE NO XCODE PROJECT"; grep -iE "error" "$OUT/igor.log" | head -20; exit 1; }
# Igor leaves Fw/ empty when it runs on the Mac itself (the IDE unzips the framework when it builds remotely)
for z in GMGameplayClips; do unzip -q -o "$WORK/proj/extensions/GMGameplayClips/iOSSourceFromMac/$z.zip" -d "$XP/Fw"; done

echo "== xcodebuild (simulator, no signing)"
# Xcode 27 builds the simulator from iOS 15; the game's own minimum (options_ios) is 15.0 too
(cd "$XP" && $HEAVY xcodebuild -project GMGameplayClips.xcodeproj -scheme GMGameplayClips -configuration Release -sdk iphonesimulator \
    -destination "generic/platform=iOS Simulator" -derivedDataPath "$WORK/dd" CODE_SIGNING_ALLOWED=NO \
    IPHONEOS_DEPLOYMENT_TARGET=15.0 ARCHS=arm64 ONLY_ACTIVE_ARCH=NO build > "$OUT/xcodebuild.log" 2>&1)
APP="$WORK/dd/Build/Products/Release-iphonesimulator/GMGameplayClips.app"
if ! grep -q "BUILD SUCCEEDED" "$OUT/xcodebuild.log"; then
    echo "XCODEBUILD FAILED"; grep -E "error:|Undefined symbols|referenced from" "$OUT/xcodebuild.log" | sort -u | head -30; exit 1
fi
echo "build ok"

# An app linked with the iOS 27 SDK must use UIKit scenes, and GameMaker 2024.14's does not: iOS 27 stops it at start.
# For this simulator test only, mark the program as linked with the iOS 18 SDK and sign it again (ad hoc).
vtool -set-build-version 7 15.0 18.0 -replace -output "$APP/GMGameplayClips.tmp" "$APP/GMGameplayClips" 2>> "$OUT/xcodebuild.log" && mv "$APP/GMGameplayClips.tmp" "$APP/GMGameplayClips"
codesign -f -s - --deep "$APP" 2>> "$OUT/xcodebuild.log"

fi
echo "== simulator"
# one simulator or emulator at a time on a small Mac
if [ -x "$HOME/tools/simlock.sh" ] && [ -z "${IN_SIMLOCK:-}" ]; then IN_SIMLOCK=1 exec "$HOME/tools/simlock.sh" bash "$0" "$WORK"; fi
UDID=$(xcrun simctl list devices | grep " $SIM_NAME (" | head -1 | sed -E 's/.*\(([0-9A-F-]{36})\).*/\1/')
if [ -z "$UDID" ]; then
    # the general runtime, not one made for a single new model (iOS-27-2-iPhone19-4)
    RUNTIME=$(xcrun simctl list runtimes | grep -E "^iOS " | grep -v unavailable | grep -vE "SimRuntime\.iOS-[0-9-]+-iPhone" | tail -1 | sed -E 's/.* - (com\.apple\.[^ ]+).*/\1/')
    # a model this runtime accepts: newer runtimes drop older phones (iOS 27.2 refuses the iPhone SE), so try the small ones first, then any
    UDID=""
    for TYPE in $( (xcrun simctl list devicetypes | grep -E "^iPhone (SE \(3rd|1[5-9]e? \(|17 \()"; xcrun simctl list devicetypes | grep -E "^iPhone ") | sed -E 's/.*\((com\.apple\.[^)]+)\).*/\1/'); do
        UDID=$(xcrun simctl create "$SIM_NAME" "$TYPE" "$RUNTIME" 2>/dev/null) && [ -n "$UDID" ] && break
        UDID=""
    done
    echo "created $SIM_NAME $UDID ($TYPE, $RUNTIME)"
fi
xcrun simctl boot "$UDID" 2>/dev/null
xcrun simctl bootstatus "$UDID" -b > /dev/null 2>&1
xcrun simctl uninstall "$UDID" "$BUNDLE" 2>/dev/null
xcrun simctl install "$UDID" "$APP" || { echo "INSTALL FAILED"; exit 1; }
xcrun simctl launch --console-pty "$UDID" "$BUNDLE" > "$OUT/console.log" 2>&1 &
LPID=$!

echo "== waiting for the autotest"
DATA=""
SECS=0
while [ $SECS -lt 1800 ]; do
    sleep 2; SECS=$((SECS + 2)); kill -0 $LPID 2>/dev/null || SECS=9999      # the app is gone
    [ -z "$DATA" ] && DATA=$(xcrun simctl get_app_container "$UDID" "$BUNDLE" data 2>/dev/null)
    LOG=$( [ -n "$DATA" ] && find "$DATA" -name "gmgameplayclips_autotest_log.txt" 2>/dev/null | head -1)
    if [ -n "$LOG" ] && grep -q "done RESULT" "$LOG"; then break; fi
done
xcrun simctl terminate "$UDID" "$BUNDLE" 2>/dev/null
kill $LPID 2>/dev/null
if [ -n "${LOG:-}" ]; then cp "$(dirname "$LOG")"/gmgameplayclips_autotest_* "$OUT/" 2>/dev/null; cat "$LOG"; else echo "NO gmgameplayclips_autotest_log.txt after ${SECS}s"; grep -iE "error|exception|crash" "$OUT/console.log" | head -20; fi
xcrun simctl shutdown "$UDID" 2>/dev/null
echo "output: $OUT"
