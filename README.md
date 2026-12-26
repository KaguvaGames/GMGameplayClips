# GMGameplayClips

Records gameplay to short MP4 videos in GameMaker, also backwards: "that was great, keep the last 15 seconds". It uses the encoder that comes with
the system or the browser, so it ships no codec and stays small. Functions start with **`gameplay_clip_`**.

```gml
// Create
gameplay_clip_start();

// Draw GUI End, every frame
gameplay_clip_capture();

// something great happened
gameplay_clip_save_last("best.mp4", 15, function(_e)
{
    if (_e.type == GameplayClipEventType.Saved) clip = _e.path;     // gameplay_clip_play(clip), gameplay_clip_share(clip, "Look!")
    if (_e.type == GameplayClipEventType.Failed) show_debug_message(_e.message);
});
```

Every function is in [docs/GUIDE.md](docs/GUIDE.md).

## When to use it

**A good choice for:**

- Saving the last 15 seconds after a great moment, on phones, computers and in browsers.
- Small downloads: it uses the video encoder of the system or browser, so it ships none of its own.

**Better with something else:**

- One still picture to share: GameMaker's screen_save or surface_save is enough.
- Other formats, or recording frame by frame: use GMFFmpeg, which adds about 5 to 12 MB to the download.
- Clips with sound on older Windows 10: it records only the picture there, so ask players to use their own recorder.

## Results by platform

Every platform ran the demo's self-test (all functions, wrong calls, pause, clear, stop with open files, 60 pictures a second, hardware and software
encoder, shutdown) and then `tools/check_clips.py` opened every saved video with another program (PyAV / FFmpeg) and checked its length, size, number of
pictures, colours of a known picture, that it is the right way up, the time of every picture, and that the sound is in step with the picture.
Runs on 2026-12-20, the real phones on 2026-12-22. After the fixes the phones led to, Windows, macOS, Linux, Edge (WebCodecs) and the Android emulator
(silent: 185 / 0, videos 182 / 0) ran again on 2026-12-22 with the numbers below; the MediaRecorder way was not run again. GameMaker runtime 2024.14.4:

| | Encoder | Self-test | Videos checked |
|---|---|---|---|
| Windows 10 (19041) | Media Foundation, Intel Quick Sync H.264 | 191 / 0 | 170 / 0 (this Windows is too old for the game's sound) |
| macOS 27, Apple M1 | VideoToolbox H.264, AAC | 185 / 0 | 206 / 0 |
| iOS simulator (iOS 27) | VideoToolbox H.264 (software: the simulator has no hardware encoder), AAC | 184 / 0 | 206 / 0 |
| iOS simulator, 2026-12-22 (iOS 27.2, iPhone 17e) | the same | 182 / 2 ** | 206 / 0 |
| iPhone 13 (real phone) | VideoToolbox H.264 (hardware), AAC | 185 / 0 | 182 / 0 * |
| Pixel 9 (real phone, Android 17) | MediaCodec, Samsung Exynos H.264 (hardware), AAC | 191 / 0 | 196 / 0 * |
| Android emulator (arm64, Android 15) | MediaCodec H.264, AAC | 185 / 0 | 206 / 0 |
| Linux (Ubuntu 22.04 library, run on 24.04, VM) | GStreamer VP9 + Opus | 183 / 0 | 206 / 0 |
| HTML5, Edge | WebCodecs H.264 (hardware), AAC | 169 / 0 | 221 / 0 |
| HTML5, Edge, forced to the fallback | MediaRecorder H.264 + AAC | 161 / 0 | 206 / 0, with looser limits for this way (lengths 0.15 s, missing pictures) |

\* The phones played the game at volume 0, so their sound tracks were checked for length and silence, not for beeps.
\*\* On the Mac's newer simulator the game itself ran at 9 frames a second (106 ms a frame without recording); two checks of how fast the buffer fills
failed there. The videos were right.

Pass numbers are checks that passed / failed. Sound against picture, the middle value of each video (+ means the sound comes later): macOS -8 to +11 ms, Android emulator +12 to +53, Linux -45 to +51,
Edge -31 to -3, its fallback -23 to +10, iOS simulator -77 to +29 (the game ran at 23 frames a second there). People notice from about 45 ms early or 125 ms late.

![The demo on macOS](docs/screenshots/macos_game.png)
More: [HTML5](docs/screenshots/html5_game.png), [Windows, playing a clip](docs/screenshots/windows_playback.png),
[Android emulator, playing a clip](docs/screenshots/android_playback.png), [iPhone 13, playing a clip](docs/screenshots/iphone_playback.png) (saved by the app itself).

## What it records
- The game's own picture: the window with or without the GUI, or any surface. No other programs, no notifications, no desktop.
- The game's own sound, taken inside the game. **No microphone**, ever.
- Size, frame rate, quality or bit rate, hardware or software encoder: see `GameplayClipOptions`.

## Permissions
| | |
|---|---|
| Windows, macOS, Linux, HTML5 | none |
| Android | none. The share menu gets the file through the extension's own content provider |
| iOS | none to record or share. When the player picks **Save Video** in the share menu, iOS asks once whether the app may add to the photos. Its text is an extension option |

## Cost

Measured inside the self-test, in one session: two seconds with the recorder on, two with it paused, six times each, at 1280 x 720 and 30 pictures a
second (the phone and the VM: their screen's shape). "A frame" is the game's whole frame.

| | A frame with | without | `gameplay_clip_capture` in the game's thread | Encoder thread, a picture | Memory, 14 s buffer |
|---|---|---|---|---|---|
| Windows, Intel graphics | 0.45 ms | 0.38 ms | 0.08 ms | 1.6 ms | 11 MB |
| macOS, Apple M1 | 0.17 ms | 0.09 ms | 0.08 ms | 0.13 ms | 12 MB |
| Android emulator, 1600 x 720 | 5.0 ms | 0.7 ms | 4.5 ms | 2.6 ms | 12 MB |
| Linux VM, 1024 x 720 | 5.9 ms | 1.8 ms | 4.1 ms | 0.9 ms | 7 MB |
| iOS simulator | 44 ms | 29 ms | 14 ms | 1.2 ms | 12 MB |
| iPhone 13, 1552 x 720, the whole window | 6.3 ms | 1.1 ms | 6.1 ms | 2.1 ms | 19 MB |
| iPhone 13, a surface of the same size | 1.6 ms | 1.1 ms | 0.5 ms | 2.1 ms | 19 MB |
| Pixel 9, 1616 x 720, the whole window | 3.4 ms | 2.6 ms | 1.0 ms | 8.7 ms | 10 MB |
| Pixel 9, a surface of the same size | 3.4 ms | 2.6 ms | 0.7 ms | 8.7 ms | 10 MB |
| HTML5, WebCodecs | 60 fps both | | 0.3 ms | (browser) | 6 MB |
| HTML5, MediaRecorder | 60 fps both | | 0.2 ms | (browser) | 8 MB |

On real graphics cards the picture is read back without waiting (the copy arrives one to three frames later), so recording costs well under a
millisecond a frame; on an iPhone only when it records a surface (see Good to know). The emulator, the VM and the simulator draw with the processor, which makes reading the picture slow there; their numbers
say little about phones. The longest frame was the same with and without recording everywhere except in those three.

Memory at 1280 x 720, 30 pictures a second and medium quality: about 0.5 MB for each second in the buffer, so about 7.5 MB for 15 seconds, and 5 to 10 MB for the pictures on their way.
`buffer_max_megabytes` (64) limits the buffer, which gets shorter instead of bigger. The last whole second always stays, so with a very low limit and a high quality it can take a little more. `gameplay_clip_get_stats()` tells the numbers while the game runs.

## Good to know
- **A clip can be up to one second longer** than you asked for: a video can only begin at a key picture, and there is one every second.
- **iPhones and iPads: record a surface,** for example `gameplay_clip_capture(application_surface)` in a Draw event. On an iPhone 13 that cost 0.5 ms a frame; the
  whole window cost 6 ms, because reading the screen makes the processor wait until the graphics chip has finished the frame.
- **Old phones and slow PCs:** pictures are dropped rather than letting the game wait; `frames_dropped` counts them. 24 pictures a second or a smaller size help.
- **Pause it** with `gameplay_clip_set_paused(true)` in menus and advertisements; the video goes on without a gap.
- **Show the player a sign** when you record, and let the player choose what is shared: names and chat of other players may be in the picture.
- **Windows:** the sound needs Windows 10 version 2004 (build 19041) with its later updates, or newer. Where Windows can't do it, the picture is recorded without sound and
  `gameplay_clip_get_support().sound_reason` says so. Windows "N" editions need Microsoft's Media Feature Pack; without it `gameplay_clip_is_supported()` is false.
- **Linux:** uses the GStreamer 1.x that the player's system has: H.264 and AAC when both encoders are there, else VP9 and Opus. Without GStreamer or a fitting encoder
  `gameplay_clip_is_supported()` is false and `gameplay_clip_get_support().reason` says what is missing. GameMaker has no video player on Linux, so `gameplay_clip_play` does nothing there.
- **Browsers:** clips live in memory until the page closes: offer `gameplay_clip_download` or `gameplay_clip_share`. Browsers without H.264 or AAC encoders make VP9 and Opus in an MP4
  file; some programs on iPhones and Macs don't open those. Without WebCodecs the extension falls back to MediaRecorder: there a clip can be up to twice as long as asked for, the next clip
  right after it is shorter, some pictures are missing (at 60 a second up to half of them), and the file may be WebM.
- `gameplay_clip_share` and `gameplay_clip_download` must be called from a tap or click.

## Is there something else like it?
Looked up on 2026-12-20:
- **YoYo Games** publishes no recorder. Its `GMEXT-Medal` tells the Medal.tv program on the PC when something happened; that program records, with its own account.
- **GMFFmpeg** also records, with the FFmpeg libraries: 5 to 12 MB more to download per platform, many formats, no browsers, and no buffer of the last seconds. Use it to convert or to
  play unusual files. GMGameplayClips is for small clips on phones, desktops and in browsers.

## Never tried
- **iPads and other phones:** only one iPhone 13 and one Pixel 9 ran the self-test, silent (the game's volume at 0), so on real phones the sound track was
  checked for its length and silence, not for its timing against the picture. Heat and battery over a long game were not measured.
- **Saving to the phone's gallery:** "Save Video" in the share menu (iOS asks the player first) was never pressed on a real phone.
- The 32-bit ARM and the x86_64 libraries for Android were built, not run (the emulator and the Pixel ran the arm64 one).
- **Sound on Windows 10:** the test PC's Windows is too old for it, so its clips had no sound. The sound was tried on one Windows 11 computer, with the library's own test and not with a game.
- Hardware encoders on Linux (VA-API, NVIDIA) and H.264 there: the test system had only VP9 and Opus.
- Browsers other than Edge. Safari and Firefox have WebCodecs or MediaRecorder too, and the extension asks them what they can do.
- Intel Macs: the library contains their code, but only an Apple M1 Mac ran it.
- The share menus were opened only where nobody has to press anything; no clip was sent to another app.
- A game on Windows with two graphics cards, HDR, or exclusive full screen.

## Support

GMGameplayClips is free, also in games that you sell (see the licence). If it helps your game, you can support Kaguva Games
on Ko-fi: https://ko-fi.com/kaguva. Tips pay for new extensions and test devices. They are never required.

## Licence
[LICENSE](LICENSE): free, also in games you sell, with the credit line "Uses GMGameplayClips by Kaguva Games". Others' work: [LICENSE-THIRD-PARTY.txt](LICENSE-THIRD-PARTY.txt).
Testing: [docs/TESTING.md](docs/TESTING.md). How it works inside: [docs/HANDOFF.md](docs/HANDOFF.md).
