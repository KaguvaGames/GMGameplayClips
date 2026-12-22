# GMGameplayClips: every function

Functions that do something return a `GameplayClipError`: `Ok` is 0, errors are below 0. `gameplay_clip_last_error()` says in words what
went wrong. What takes time tells its result to the callback you gave: `function(_event) { ... }` with a `GameplayClipEvent`. Each save,
each recording and the recorder itself end with exactly one last event, `Saved`, `Failed`, `Stopped` or `Shared`.

When a function answers with an error at once, its callback is not called.

## The recorder

### `gameplay_clip_start([options], [callback])`
Turns the recorder on. From now on the last seconds stay in memory, already compressed. The encoder itself starts with the first
picture. The callback gets `Started` (with the encoder's name, width and height), later `Stopped` or `Failed`.

```gml
var _o = new GameplayClipOptions();     // every field may be left out
_o.width = 1280;                        // set both or none. None: the picture's own shape, its short side at most 720
_o.height = 720;                        // 64 to 3840, rounded to 16
_o.frame_rate = 30;                     // 5 to 60
_o.buffer_seconds = 15;                 // how far gameplay_clip_save_last reaches back: 0 (off) to 120
_o.buffer_max_megabytes = 64;           // the buffer gets shorter rather than bigger than this (the last whole second always stays)
_o.quality = GameplayClipQuality.Medium;
_o.bitrate = 0;                         // bits a second instead of quality
_o.sound = GameplayClipSound.Game;      // or None
_o.encoder = GameplayClipEncoder.Auto;  // the hardware's, else the system's software encoder
gameplay_clip_start(_o, function(_e) { if (_e.type == GameplayClipEventType.Failed) show_debug_message(_e.message); });
```

When the picture and the video have different shapes, black bars fill the rest: nothing is stretched.

### `gameplay_clip_capture([surface])`
Gives the recorder this frame's picture. Call it once every frame, in **Draw GUI End**, where the picture is complete. It takes a picture
only when one is due (30 a second by default), and does nothing while the recorder is off. Without an argument it records the window's
picture with the GUI. With a surface it records that one, for example `application_surface` to leave the GUI out; draw your GUI
afterwards. On iPhones and iPads a surface is much cheaper than the window (an iPhone 13: 0.5 ms a frame
against 6 ms), because reading the screen makes the processor wait for the graphics chip.

### `gameplay_clip_stop()`
Turns the recorder off and forgets the buffer. Saves and a recording that are still open are completed first.

### `gameplay_clip_set_paused(paused)`
Leaves out what happens from now on: a pause menu, an advertisement, a shop. The video goes on without a gap when you call it with
`false`. The same happens by itself when the game gives no picture for a second, for example when a phone's player leaves the app.

### `gameplay_clip_clear_buffer()`
Forgets the last seconds, for example when a new match starts, so a clip can't show the end of the old one.

### `gameplay_clip_is_running()`, `gameplay_clip_is_recording()`
On or off; a recording is open or not.

### `gameplay_clip_get_stats()` → `GameplayClipStats`
| Field | Meaning |
|---|---|
| `running`, `recording`, `paused` | as it is now |
| `width`, `height`, `frame_rate`, `bitrate` | what is used |
| `encoder`, `hardware`, `video_codec` | the encoder's name, whether it is hardware, `"h264"` or `"vp9"` |
| `sound`, `sound_message` | the game's sound is recorded; if not, why |
| `buffer_seconds`, `buffer_bytes` | what `gameplay_clip_save_last` can save now, and how big it is |
| `memory_bytes` | all the recorder's memory |
| `frames_captured`, `frames_encoded`, `frames_dropped` | pictures; dropped ones were left out because something was too slow |
| `capture_ms` | the native part's time in the game's thread for one picture (average) |
| `encode_ms` | time of one picture in the encoder (average), outside the game's thread |
| `recorded_seconds`, `recorded_bytes` | the open recording |

## Clips

### `gameplay_clip_save_last(path, seconds, [callback])`
Writes the last `seconds` to an `.mp4` file; 0 means everything in the buffer. Play and recording go on meanwhile. A video can only begin at a key
picture, and there is one every second, so a clip may be up to one second longer than you asked for. The path is a file name, as
for GameMaker's own file functions: it goes to the save folder. A full path works too where the system allows it. The callback gets `Saved` with `path`, `seconds`, `bytes`,
`frames`, `width` and `height`, or `Failed`.

Wait a moment before you save, so that the clip also shows what happened after the great moment:

```gml
if (combo >= 10) call_later(1.5, time_source_units_seconds, function() { gameplay_clip_save_last("best.mp4", 12, clip_saved); });
```

### `gameplay_clip_record_start(path, [callback])`
Records from now on until `gameplay_clip_record_stop()`. It writes as it goes, so length doesn't cost memory (in browsers it does). About once a second the callback gets
`Progress` with `seconds` and `bytes`. The buffer works at the same time.

### `gameplay_clip_record_stop()`, `gameplay_clip_record_cancel()`
Completes the file, or throws it away: the callback then gets `Failed` with `GameplayClipError.Cancelled`.

## The finished file

### `gameplay_clip_play(path)`
Opens the clip with GameMaker's `video_open`. Draw it with `video_draw()` and close it with `video_close()`.

### `gameplay_clip_get_url(path)`
The address `video_open` needs: the full path, or a `blob:` address in browsers.

### `gameplay_clip_share(path, text, [callback])`
Opens the system's share menu (Android, iOS, macOS, and browsers that can share files). On Windows and Linux it shows the file in its folder.
Call it from a tap or click; browsers insist on that. The callback gets `Shared`, or `Failed` with `Cancelled` when the player closed the menu.

### `gameplay_clip_download(path)`
Browsers only: the browser saves the video as a download. Elsewhere `NotSupported`.

### `gameplay_clip_delete(path)`
Deletes a clip. In browsers it frees the memory; clips there are gone anyway when the page closes.

## What this device can do

### `gameplay_clip_is_supported()`
True when there is an encoder. Ask before you show a "save clip" button.

### `gameplay_clip_get_support()` → `GameplayClipSupport`
`supported` and `reason`, `video_codec` and `sound_codec`, `sound` and `sound_reason`, `share_menu` (a real share menu exists), `download`.

### `gameplay_clip_last_error()`, `gameplay_clip_get_version()`
The last error in words; the extension's version.

### `gameplay_clip_shutdown()`
Stops everything. GameMaker calls it by itself when the game ends.

## Errors

| `GameplayClipError` | |
|---|---|
| `Ok` 0 | |
| `NotSupported` -1 | this system has no encoder the extension can use |
| `InvalidArgument` -2 | `gameplay_clip_last_error()` names the argument |
| `NotRunning` -3 | call `gameplay_clip_start` first |
| `AlreadyRunning` -4, `AlreadyRecording` -5, `NotRecording` -6 | |
| `NothingRecorded` -7 | no picture yet, or `buffer_seconds` is 0 |
| `EncoderFailed` -8 | the system's encoder gave up. The recorder is off then |
| `FileFailed` -9, `FileNotFound` -10 | |
| `GraphicsFailed` -11 | the picture could not be read |
| `Cancelled` -12 | |
| `Busy` -13 | the share menu is already open |
