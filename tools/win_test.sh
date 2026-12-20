#!/bin/bash
# Builds the library on the Windows PC, runs the demo's self-test there and brings back the library, the log, the pictures and the videos.
# Usage: tools/win_test.sh <folder for the results>
cd "$(dirname "$0")/.."
OUT=${1:?folder for the results}; mkdir -p "$OUT"
bash tools/sync_win.sh gc_build.ps1
bash tools/sync_win.sh gc_task.ps1 | tee "$OUT/task.txt"
rm -f "$OUT"/*.mp4 "$OUT"/*.png
scp -q "windowspc:C:/gmx/gmgameplayclips/GMGameplayClips/source/GMGameplayClips_gml/extensions/GMGameplayClips/GMGameplayClips.dll" source/GMGameplayClips_gml/extensions/GMGameplayClips/
scp -q "windowspc:C:/gmx/gmgameplayclips/work/out/*" "$OUT/"
