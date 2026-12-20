#!/bin/bash
# Builds the iPhone library and the demo on the Mac (ssh macmini), runs the self-test in its own simulator and brings everything here:
#     bash tools/ios_test.sh <out folder>
cd "$(dirname "$0")/.."
O="${1:?out folder}"; rm -rf "$O"; mkdir -p "$O"
bash tools/sync_mac.sh "bash tools/mac/gc_ios_sim.sh" > "$O/run.txt" 2>&1
grep -v "^PASS" "$O/run.txt"; echo "passed: $(grep -c ^PASS "$O/run.txt")"
scp -q 'macmini:/tmp/gmx_gmgameplayclips_sim/out/gmgameplayclips_autotest_*' "$O/" 2>/dev/null
mkdir -p source/GMGameplayClips_gml/extensions/GMGameplayClips/iOSSourceFromMac
scp -q macmini:Github/GMGameplayClips/source/GMGameplayClips_gml/extensions/GMGameplayClips/iOSSourceFromMac/GMGameplayClips.zip source/GMGameplayClips_gml/extensions/GMGameplayClips/iOSSourceFromMac/ 2>/dev/null
"${PYTHON:-python}" tools/check_clips.py "$O" | tee "$O/check.txt"
