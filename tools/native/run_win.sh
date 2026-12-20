#!/bin/bash
# Builds GMGameplayClips.dll on the Windows PC and tests it there without GameMaker:  bash tools/native/run_win.sh <folder for the results>
# EXE=<folder>: also brings the test program and its library there, to run it on another PC: library_test.exe out GMGameplayClips.dll
# SYMBOLS=1: after a crash, names and line numbers. Don't ship that library: build it again without
cd "$(dirname "$0")/../.."; O="${1:?folder}"; rm -rf "$O"; mkdir -p "$O"
bash tools/sync_win.sh gc_build.ps1
ssh windowspc 'powershell -NoProfile -ExecutionPolicy Bypass -File C:\gmx\gmgameplayclips\GMGameplayClips\tools\native\gc_native.ps1'"${SYMBOLS:+ -Symbols}" 2>/dev/null
scp -q "windowspc:C:/gmx/gmgameplayclips/native/out/*" "$O/"
[ -n "${SYMBOLS:-}" ] || scp -q "windowspc:C:/gmx/gmgameplayclips/GMGameplayClips/source/GMGameplayClips_gml/extensions/GMGameplayClips/GMGameplayClips.dll" source/GMGameplayClips_gml/extensions/GMGameplayClips/
[ -z "${EXE:-}" ] || { mkdir -p "$EXE/out"; scp -q "windowspc:C:/gmx/gmgameplayclips/native/library_test.exe" "windowspc:C:/gmx/gmgameplayclips/native/GMGameplayClips.dll" "$EXE/"; }
ssh windowspc 'rmdir /s /q C:\gmx\gmgameplayclips\native' 2>/dev/null
grep -v "GMGameplayClips PASS" "$O/console.log"
"${PYTHON:-python}" tools/check_clips.py "$O" --late 20
