# Testing

## With GameMaker
The demo project tests itself: page **Test**, or start it with `GMGAMEPLAYCLIPS_AUTOTEST=1` (phones: `-Autotest` of `tools/windows/gc_android.ps1`, or the configuration `Autotest`).
It ends with `GMGameplayClips done RESULT=PASS passed=N failed=0` and leaves its videos in the save folder.

| | |
|---|---|
| Windows | `bash tools/win_test.sh <folder>` |
| macOS | `bash tools/mac_test.sh <folder>` |
| iOS simulator | `bash tools/ios_test.sh <folder>` |
| Android emulator | `bash tools/android_test.sh <folder>` (libraries first: `tools/android_libs.sh <build folder>`) |
| Linux | `bash tools/linux_run.sh` |
| HTML5 | `bash tools/web/run_web.sh <folder>`; `NOBUILD=1 SIMPLE=1` for the way without WebCodecs; `ON_PC=1` runs Edge on another Windows PC (`ssh windowspc`) |

## Without GameMaker
The library alone, with the same picture, the same beeps and the same checks:

| | |
|---|---|
| Windows | `bash tools/native/run_win.sh <folder>` |
| Linux | `bash tools/native/run_linux.sh <folder>` |
| browsers | `bash tools/web/run_library.sh <folder>`, and with `simple` for the way without WebCodecs |

## The videos, opened by another program
`python tools/check_clips.py <folder>` opens every video with PyAV (FFmpeg) and checks:
- size, number of pictures and length, against what the extension said
- the colours of the four corners, and by their places that the picture is the right way up
- the time of every picture: the test picture carries a clock of 24 bits
- that sound and picture are in step: every second a white box flashes and a beep starts in the same frame
- black bars where they belong, and a pause that is cut out
