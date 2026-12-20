#!/bin/bash
# The Android self-test: builds the APK on the laptop, runs it on the Mac's emulator, fetches the videos and checks them.
#     bash tools/android_test.sh <work folder>     NOBUILD=1: the last APK again
set -u
cd "$(dirname "$0")/.."; O="${1:?work folder}"; M=${MAC:-macmini}; mkdir -p "$O"
[ -n "${NOBUILD:-}" ] || { rm -rf "$O"/src_* "$O"/*.apk; powershell -NoProfile -ExecutionPolicy Bypass -File tools/windows/gc_android.ps1 -Out "$(cygpath -w "$O")" -Autotest; }
APK=$(ls -t "$O"/gmgameplayclips-autotest-*.apk 2>/dev/null | head -1)
[ -n "$APK" ] || { echo "NO APK"; tail -5 "$O"/igor_*.log; exit 1; }
rm -rf "$O"/src_*
scp -q "$APK" $M:/tmp/gmgameplayclips.apk && scp -q tools/mac/gc_android_run.sh $M:/tmp/gc_android_run.sh
ssh $M 'bash /tmp/gc_android_run.sh /tmp/gmgameplayclips.apk 900; rm -f /tmp/gmgameplayclips.apk /tmp/gc_android_run.sh' > "$O/run.log" 2>&1
grep -v " PASS " "$O/run.log"
rm -rf "$O/run"; mkdir "$O/run"; scp -q "$M:emu/com.kaguva.gmgameplayclips/*" "$O/run/"
"${PYTHON:-python}" tools/check_clips.py "$O/run"
