#!/bin/bash
# Builds the library and the demo on the Mac (ssh macmini), runs the self-test there and brings everything here:
#     bash tools/mac_test.sh <out folder>
cd "$(dirname "$0")/.."
O="${1:?out folder}"; rm -rf "$O"; mkdir -p "$O"
bash tools/sync_mac.sh "~/tools/heavy.sh bash tools/mac/gc_run_mac.sh" > "$O/run.txt" 2>&1
grep -v "^PASS" "$O/run.txt"; echo "passed: $(grep -c ^PASS "$O/run.txt")"
scp -q 'macmini:/tmp/gmx_gmgameplayclips/out/gmgameplayclips_autotest_*' "$O/" 2>/dev/null
scp -q macmini:Github/GMGameplayClips/source/GMGameplayClips_gml/extensions/GMGameplayClips/libGMGameplayClips.dylib source/GMGameplayClips_gml/extensions/GMGameplayClips/ 2>/dev/null
"${PYTHON:-python}" tools/check_clips.py "$O" | tee "$O/check.txt"
