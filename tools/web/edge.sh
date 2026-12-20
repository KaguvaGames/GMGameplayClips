#!/bin/bash
# edge.sh <url on 127.0.0.1> <port of that url> <output folder> <plan.json>: runs gc_cdp.mjs with a headless Edge, here or with ON_PC=1 on the
# Windows PC (ssh windowspc, both ports through one tunnel). EDGE_GPU= : without the graphics card
W="$(cd "$(dirname "$0")" && pwd)"; FLAG=--autoplay-policy=no-user-gesture-required
if [ -z "${ON_PC:-}" ]; then EDGE_GPU=${EDGE_GPU-1} EDGE_ARGS=$FLAG node "$W/gc_cdp.mjs" "$1" "$3" "$4"; rm -rf "$3"/profile_*; exit; fi
DP=$(($2 + 20000)); DIR="C:\\gmx\\gmgameplayclips\\edge_$2"; TASK=gmx_gmgameplayclips_edge
[ -n "${EDGE_GPU-1}" ] || FLAG="$FLAG --use-angle=swiftshader --enable-unsafe-swiftshader"
# a task in the desktop session: a program started straight from SSH has no graphics card. Headless: nothing is seen
printf '"C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe" --headless=new --remote-debugging-port=%s --user-data-dir=%s --no-first-run %s --mute-audio --window-size=1280,720 about:blank\r\n' "$DP" "${DIR//\\\\/\\}" "$FLAG" > "$3/edge.cmd"
ssh -o BatchMode=yes windowspc "if not exist $DIR mkdir $DIR" 2>/dev/null
scp -q "$3/edge.cmd" "windowspc:C:/gmx/gmgameplayclips/edge_$2/edge.cmd"; rm "$3/edge.cmd"
ssh -o BatchMode=yes windowspc "schtasks /Create /TN $TASK /TR $DIR\\edge.cmd /SC ONCE /ST 00:00 /IT /F >nul & schtasks /Run /TN $TASK >nul" 2>/dev/null
ssh -N -o BatchMode=yes -o ExitOnForwardFailure=yes -L $DP:127.0.0.1:$DP -R $2:127.0.0.1:$2 windowspc > /dev/null 2>&1 < /dev/null &
T=$!
EDGE_PORT=$DP node "$W/gc_cdp.mjs" "$1" "$3" "$4"
kill $T 2>/dev/null
ssh -o BatchMode=yes windowspc "schtasks /End /TN $TASK >nul 2>nul & schtasks /Delete /TN $TASK /F >nul & ping -n 4 127.0.0.1 >nul & rmdir /s /q $DIR" 2>/dev/null
