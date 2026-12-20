#!/bin/bash
# Tests libGMGameplayClips.so without GameMaker on the Linux machine's desktop:  bash tools/native/run_linux.sh <folder for the results>
cd "$(dirname "$0")/../.."; O="${1:?folder}"; H=${LINUX:-ubuntuvm}; rm -rf "$O"; mkdir -p "$O"
ssh $H 'mkdir -p ~/gmgameplayclips_native'
scp -q tools/native/library_test.cpp source/GMGameplayClips_gml/extensions/GMGameplayClips/libGMGameplayClips.so $H:gmgameplayclips_native/
ssh $H 'cd ~/gmgameplayclips_native && rm -rf out && { command -v g++ >/dev/null && g++ -std=c++20 -O2 library_test.cpp -o library_test -lX11 -lGL -lpulse -ldl -lpthread || jammy clang++ -std=c++20 -O2 library_test.cpp -o library_test -lX11 -lGL -lpulse -ldl -lpthread; } </dev/null &&
  export DISPLAY=:0 XAUTHORITY=/run/user/$(id -u)/gdm/Xauthority XDG_RUNTIME_DIR=/run/user/$(id -u) && timeout 200 ./library_test out ./libGMGameplayClips.so' 2>&1 | grep -v "^GMGameplayClips PASS\|^\*\*"
scp -q "$H:gmgameplayclips_native/out/*" "$O/"; ssh $H 'rm -rf ~/gmgameplayclips_native' 2>/dev/null
"${PYTHON:-python}" tools/check_clips.py "$O" --late 20
