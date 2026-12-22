# For whoever works on GMGameplayClips next

## Where things are
`E` = `source/GMGameplayClips_gml/extensions/GMGameplayClips`

| | |
|---|---|
| `E/source/spec.gmidl` | the functions. After a change: `tools/extgen.sh`, then `python tools/gen_project.py`. Never edit `code_gen` or `GMGameplayClips_API` by hand |
| `E/source/src/core` | the same on every native platform: `gc_recorder` (time line, rolling buffer, saves), `gc_mp4` (the file), `gc_sound` (puts sound on the video's time line), `gc_tap` (from the sound hook to the reader) |
| `E/source/src/native` | the functions of `spec.gmidl` |
| `E/source/src/win`, `apple`, `android`, `linux`, `gl` | pictures, encoders and sound of each system |
| `E/GMGameplayClips.js` | all of it again for browsers, and extgen's wire format by hand. **Keep its rules in step with `core`** |
| `scripts/GMGameplayClips_Tools` | `gameplay_clip_capture` and `gameplay_clip_play`; shader `shd_clips_pack` |
| `scripts/scr_clips_*`, `obj_clips_app` | the demo and the self-test |

## How it works
1. `gameplay_clip_capture` asks `gameplay_clip_core_frame_due`: 0 no, 1 give the surface as it is (Apple: the graphics card copies it into the encoder's own
   picture), 2 packed to NV12 by the shader (a quarter as wide, one and a half times as high), 3 the browser's canvas.
2. The picture comes back from the graphics card one to three frames later, without waiting, and goes to the encoder's thread.
3. Compressed packets go into the rolling buffer (it always begins with a key picture; there is one every second) and, when a recording is open, also to its file.
4. A save collects the packets and writes the MP4. A file is called `<path>.part` until it is complete.

Pictures lie on a fixed grid (1 / frame rate). The sound is written onto the same time line by the clock, and small drifts are followed slowly.

## The game's sound without a permission
GameMaker has no function for "all the sound the game plays", so the extension listens inside the game's own process:

| | |
|---|---|
| macOS | our library starts before the sound does, replaces the runner's entry for `AudioUnitSetProperty`, and puts its own render callback in front |
| iOS | the same function in the static library, which the linker finds first |
| Android | the entry of `aluMixData` in `libyoyo.so` |
| Linux | the game's entry for `pa_stream_write` |
| Windows | WASAPI process loopback: the system hands a program its own sound, Windows 10 build 19041 with its later updates, and newer; asked once at the start, since the number alone does not tell |
| browsers | `AudioNode.connect`: what goes to the loudspeakers also goes to a node of ours. GameMaker connects its main volume before it loads extensions, so that node is looked up among the page's global variables (`tapEarlier`) |

If a new GameMaker runtime changes these, the videos get silent and `gameplay_clip_get_stats().sound_message` says why; nothing else breaks. Check it with every runtime.

## Traps
- Inside a GML struct literal `self` is the new struct: use a local variable for the outer one.
- `gameplay_clip_capture` belongs in Draw GUI End. In earlier events the picture is not complete.
- iOS needs the text `NSPhotoLibraryAddUsageDescription` (extension option), or the app ends when the player taps Save Video.
- MP4 edit lists: the encoder's silence at the start (AAC: 2112 samples on Apple, 1024 in Media Foundation and most others) is skipped with them. A wrong number shows
  as sound that is early or late by some 20 ms: `tools/check_clips.py` measures it.
- HTML5: GameMaker collects the draws of a frame and runs them later. `draw_flush` doesn't change that, `surface_free` does: `gameplay_clip_capture` frees a surface of 1 x 1
  before it reads the picture.
- HTML5: `video_open` puts the game's folder in front of `blob:` addresses. `gameplay_clip_get_url` makes the page take it away again for our own clips.
- HTML5: the browser answers only after a moment which encoders it has. Pictures before that are left out (`answered`), or the clip would have no sound.
- HTML5: `MediaRecorder` drops the silence of a game that plays nothing, and what comes later moves forward. A tone far too quiet to hear keeps it going.
- HTML5: the encoder's silence in front of AAC is different in each browser and system, so it is measured once with a beep (`learnPriming`).
- HTML5: GameMaker's web player (2024.14.4) plays `audio_create_buffer_sound` right only with `buffer_u8`. `buffer_s16` comes out moved down by one and cut off there, so the
  clip sounds bad because the game does. `demo_sound` makes 8-bit sounds in browsers.
- A game that draws into the room: without views the room fills the application surface, so positions are in room units, whatever the surface's size. The demo got this wrong first,
  and its clips looked cut off on a phone.
- Encoders that work on their own thread (GStreamer, MediaCodec) must also be asked for finished **sound** while the game is paused, or a clip saved then ends without its last 0.2 s.
- Some encoders write colours with the full range of 0 to 255 (Edge on some graphics cards). The file says so, and players follow it; a checker must too.
- The iOS simulator draws large shapes with noise in them, with and without the recorder.
- Android, Codec2 (a Pixel 9, 2026-12-22): when the encoder's rows are wider than the picture (stride 1664 for 1616), its input buffer ends at the last
  byte the picture uses, 48 bytes short of stride x rows x 1.5. Asking for the full size failed every picture ("the encoder's memory is too small").
  The emulator's sizes (1600, 1280, 640, 368, 320) never have padding, so only a real phone showed it.
- A save of the whole buffer (seconds 0) must reach back `buffer_seconds` and no further: while a save waits the buffer is not trimmed, and an encoder
  that runs behind (a slow simulator) left 5.4 s in a 3 s buffer.
- iPhone (OpenGL ES 2 over Metal): reading the screen in Draw GUI End makes the processor wait for the graphics chip, about 6 ms a frame on an
  iPhone 13. A surface is read from its own texture and costs 0.5 ms.
- Real phones get a silent build (`gc_android.ps1 -Silent`, or `global.silent`): master gain 0, and `check_clips.py` then checks that the sound track
  is there and silent instead of finding the beeps.
