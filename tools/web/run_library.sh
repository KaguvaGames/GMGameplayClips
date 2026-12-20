#!/bin/bash
# ON_PC=1: Edge on the Windows PC (edge.sh)
# Tests GMGameplayClips.js alone, without a GameMaker build, in headless Edge:  bash tools/web/run_library.sh <work folder> [simple]
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; O="${1:?work folder}"; rm -rf "$O"; mkdir -p "$O/site/ext" "$O/run"
cp "$ROOT/source/GMGameplayClips_gml/extensions/GMGameplayClips/GMGameplayClips.js" "$O/site/ext/"
cp "$ROOT/source/GMGameplayClips_gml/shaders/shd_clips_pack/shd_clips_pack.fsh" "$O/site/shader"
cp "$ROOT/tools/web/library_test.html" "$O/site/index.html"
echo '{"timeout":180000,"steps":[{"until":"done RESULT","timeout":150000},{"shot":"page"}]}' > "$O/plan.json"
PORT=$((20000 + RANDOM % 20000))
python "$ROOT/tools/web/serve.py" "$O/site" $PORT --save "$O/run" > "$O/serve.log" 2>&1 & SERVER=$!
bash "$ROOT/tools/web/edge.sh" "http://127.0.0.1:$PORT/index.html?simple=$([ "${2:-}" = simple ] && echo 1 || echo 0)" $PORT "$O/run" "$O/plan.json"
kill $SERVER 2>/dev/null; rm -rf "$O"/run/profile_*
sed 's/.*GMGameplayClips /GMGameplayClips /' "$O/run/console.txt" > "$O/run/console.log"; rm "$O/run/console.txt"
grep -v "GMGameplayClips PASS" "$O/run/console.log"
"${PYTHON:-python}" "$ROOT/tools/check_clips.py" "$O/run"
