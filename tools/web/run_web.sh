#!/bin/bash
# Builds the GMGameplayClips demo for HTML5 (Igor) on the laptop, runs the autotest in headless Edge with the real graphics card
# and checks the videos:  bash tools/web/run_web.sh <work folder>
#   NOBUILD=1: the last build again. ONLYBUILD=1: no run. SIMPLE=1: as a browser without WebCodecs. ON_PC=1: Edge on the Windows PC
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; WORK="${1:?work folder}"; mkdir -p "$WORK"
if [ -z "${NOBUILD:-}" ]; then
    powershell -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$ROOT/../GameNetworkingSockets/tools/html5_check/build_html5.ps1")" \
        -Project "$(cygpath -w "$ROOT/source/GMGameplayClips_gml/GMGameplayClips.yyp")" -Out "$(cygpath -w "$WORK")"
    [ -f "$WORK/out/game.zip" ] || { echo "BUILD FAILED"; grep -iE "error" "$WORK/build.log" | head -20; exit 1; }
    tr -d "\000" < "$WORK/build.log" | grep -aiE "error : gml" && { echo "COMPILE ERRORS"; exit 1; }
    rm -rf "$WORK/site" "$WORK/proj" "$WORK/cache" "$WORK/temp"; mkdir -p "$WORK/site"; (cd "$WORK/site" && unzip -q ../out/game.zip)
fi
[ -n "${ONLYBUILD:-}" ] && exit 0
RUN="$WORK/run${SIMPLE:+_simple}"; rm -rf "$RUN"; mkdir -p "$RUN"
PORT=$((20000 + RANDOM % 20000)); PLAN="$ROOT/tools/web/plan_autotest.json"
if [ -n "${SIMPLE:-}" ]; then sed 's/"steps"/"pre": [{"cdp":["Page.addScriptToEvaluateOnNewDocument",{"source":"window.GMGameplayClipsSimple=true"}]}], "steps"/' "$PLAN" > "$RUN/plan.json"; PLAN="$RUN/plan.json"; fi
python "$ROOT/tools/web/serve.py" "$WORK/site" $PORT --save "$RUN" > "$WORK/serve.log" 2>&1 & SERVER=$!
bash "$ROOT/tools/web/edge.sh" "http://127.0.0.1:$PORT/index.html?autotest=1" $PORT "$RUN" "$PLAN"
kill $SERVER 2>/dev/null; rm -rf "$RUN"/profile_* "$RUN/plan.json"
sed 's/.*GMGameplayClips /GMGameplayClips /' "$RUN/console.txt" > "$RUN/console.log"; rm "$RUN/console.txt"
grep -E "GMGameplayClips |\[exception\]|\[timeout\]|\[saved\]|\[eval\]|Unhandled|\[cdp-error\]" "$RUN/console.log" | grep -v "PASS "
"${PYTHON:-python}" "$ROOT/tools/check_clips.py" "$RUN"
