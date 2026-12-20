#!/bin/bash
# Copies the repo (without build outputs) to the Windows PC (C:\gmx\gmgameplayclips\GMGameplayClips).
# Usage: tools/sync_win.sh [script under tools/windows to run there, e.g. gc_build.ps1 or gc_task.ps1]
set -e
cd "$(dirname "$0")/../.."
TAR="$(cygpath -u "${TMP:-/tmp}")/gmgameplayclips_sync.tar"
tar cf "$TAR" --exclude=out --exclude=_dl --exclude='*.zip' --exclude='*.dylib' --exclude='*.so' --exclude=extra --exclude='*.dll' --exclude=iOSSourceFromMac GMGameplayClips
ssh windowspc 'if not exist C:\gmx\gmgameplayclips mkdir C:\gmx\gmgameplayclips' >/dev/null 2>&1
scp -q "$TAR" windowspc:C:/gmx/gmgameplayclips/gmgameplayclips.tar
ssh windowspc 'cd C:\gmx\gmgameplayclips && tar xf gmgameplayclips.tar' 2>/dev/null
[ -n "${1:-}" ] && ssh windowspc "powershell -NoProfile -ExecutionPolicy Bypass -File C:\gmx\gmgameplayclips\GMGameplayClips\tools\windows\\$1" 2>/dev/null \
  | grep -v '^\*\*\*\*\|^Windows PowerShell\|^Start time\|^Username\|^RunAs\|^Configuration\|^Machine\|^Host Application\|^Process ID\|^PS\|^BuildVersion\|^CLRVersion\|^WSManStack\|^SerializationVersion\|^Transcript\|^End time'
exit 0
