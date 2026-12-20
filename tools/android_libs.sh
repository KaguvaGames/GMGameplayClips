#!/bin/bash
# Builds libGMGameplayClips.so for every kind of Android processor into AndroidSource/libs, in Git Bash on Windows.
# Needs cmake and ninja on the PATH and ANDROID_NDK_HOME (r27 or newer). Build trees go to $1, outside the repo. $2: only these kinds.
cd "$(dirname "$0")/../source/GMGameplayClips_gml/extensions/GMGameplayClips/source" || exit 1
B="${1:?build folder}"
for a in ${2:-arm64-v8a armeabi-v7a x86_64}; do
    cmake --preset android-$a-release -B "$B/$a" > "$B.$a.log" 2>&1 && cmake --build "$B/$a" -j 4 >> "$B.$a.log" 2>&1 || { echo "FAILED $a"; grep -E "error|Error" -A3 "$B.$a.log" | head -30; exit 1; }
    grep -E "warning: " "$B.$a.log" | sort -u | head
    S="../AndroidSource/libs/$a/libGMGameplayClips.so"
    "$(ls "$ANDROID_NDK_HOME"/toolchains/llvm/prebuilt/*/bin/llvm-strip* | head -1)" --strip-unneeded "$S"
    echo "$a $(wc -c < "$S") bytes, pages $("$(ls "$ANDROID_NDK_HOME"/toolchains/llvm/prebuilt/*/bin/llvm-readelf* | head -1)" -lW "$S" | grep LOAD | awk '{print $NF}' | sort -u)"
done
