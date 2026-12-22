// The self-test: every function, calls in the wrong order, every way to end, and what recording costs.
// Its picture and its beeps can be read back from the videos: tools/check_clips.py does that with another program.

#macro CLIPS_PREFIX "gmgameplayclips_autotest_"

/// A step is a method. expect(n) waits for n final events, hold(seconds) waits for time; then the next step runs
function ClipsChecks() constructor
{
    step = 0;
    done = false;
    waiting = 0;
    since = current_time;
    hold_until = 0;
    support = gameplay_clip_get_support();
    source = -1;            // a surface to record instead of the window
    source_w = 0;
    source_h = 0;
    capturing = true;
    beep = demo_sound(0.1, function(_t) { return 0.6 * sin(2 * pi * 1000 * _t); });
    simple = false;    // a browser's MediaRecorder: whole files only, so clips are longer or shorter than asked for, and less is known
    next_beep = 0;
    flash_until = 0;
    now = 0;                // the scene's clock, milliseconds
    started = get_timer();
    events = {};            // path -> { progress, finals, last }
    list = [];              // facts of the saved clips, for the other program
    stopped = 0;
    started_events = 0;
    failed = undefined;
    cost = undefined;
    video = undefined;
    capture_error = 0;
    noise = false;
    frame_ms = 16;          // how long a frame of this game takes: a simulator without a graphics card draws 7 a second, and no video has more
    longest_ms = 16;        // the longest one, slowly forgotten
    frame_at = get_timer();
    paused_at = 0;
    paused_ms = 0;

    static file = function(_name) { return CLIPS_PREFIX + _name + ".mp4"; };
    static expect = function(_n) { waiting += _n; since = current_time; };
    static arrived = function() { waiting--; };
    /// The pictures a second that a video of _fps can have here
    static possible = function(_fps) { return frame_ms > 1100 / _fps ? 1000 / frame_ms : _fps; };
    static slow = function() { return frame_ms > 40; };
    static hold = function(_seconds) { hold_until = current_time + _seconds * 1000; };

    static update = function()
    {
        now = (get_timer() - started) div 1000;
        var _ms = min(500, (get_timer() - frame_at) / 1000);
        frame_ms = lerp(frame_ms, _ms, 0.1);
        longest_ms = max(_ms, longest_ms * 0.9995);
        frame_at = get_timer();
        if (now >= next_beep)
        {
            // the flash is drawn in the same frame
            audio_play_sound(beep.sound, 10, false);
            next_beep = now + 1000;
            flash_until = now + 100;
        }
        if (cost != undefined) cost_update();
        if (video != undefined) { video_update(); return; }
        if (current_time < hold_until) return;
        if (waiting > 0)
        {
            if (current_time - since < 20000) return;
            check("step " + string(step) + " answers in time", false, string(waiting) + " events are missing");
            waiting = 0;
        }
        if (step >= array_length(steps)) { done = true; return; }
        var _s = steps[step++];
        _s();
    };

    static draw_scene = function(_w, _h)
    {
        demo_scene(_w, _h, now, now < flash_until);
        if (!noise) return;
        // something that no encoder can make small
        for (var _i = 0; _i < 600; _i++)
        {
            draw_set_colour(irandom($FFFFFF));
            draw_rectangle((_i % 60) / 60 * _w, (0.64 + (_i div 60) * 0.016) * _h, (_i % 60 + 1) / 60 * _w - 1, (0.656 + (_i div 60) * 0.016) * _h - 1, false);
        }
        draw_set_colour(c_white);
    };
    static capture = function()
    {
        var _r = GameplayClipError.Ok;
        if (!capturing) return;
        if (source_w > 0)
        {
            if (!surface_exists(source)) source = surface_create(source_w, source_h);
            surface_set_target(source);
            draw_scene(source_w, source_h);
            surface_reset_target();
            var _t = get_timer();
            _r = gameplay_clip_capture(source);
            global.demo_capture_us = get_timer() - _t;    // only the call (Draw GUI End times everything)
            global.demo_capture_set = true;
        }
        else _r = gameplay_clip_capture();
        if (_r != GameplayClipError.Ok && capture_error == 0) { capture_error = _r; demo_log("capture: " + string(_r) + " " + gameplay_clip_last_error()); }
    };
    static set_source = function(_w, _h)
    {
        if (surface_exists(source)) surface_free(source);
        source = -1;
        source_w = _w;
        source_h = _h;
    };

    static options = function(_fields)
    {
        var _o = new GameplayClipOptions(), _names = variable_struct_get_names(_fields);
        for (var _i = 0; _i < array_length(_names); _i++) _o[$ _names[_i]] = _fields[$ _names[_i]];
        return _o;
    };
    static start = function(_fields = undefined)
    {
        capture_error = 0;
        return gameplay_clip_start(_fields == undefined ? undefined : options(_fields), method(self, function(_e)
        {
            if (_e.type == GameplayClipEventType.Started) { started_events++; simple = string_pos("MediaRecorder", _e.message) > 0; demo_log("encoder: " + _e.message + " " + string(_e.width) + " x " + string(_e.height)); }
            if (_e.type == GameplayClipEventType.Failed) { failed = _e; demo_log("recorder failed: " + string(_e.error) + " " + _e.message); }
            if (_e.type == GameplayClipEventType.Stopped) stopped++;
            arrived();
        }));
    };
    /// Events of a file. _facts: what must be in it; undefined: it must fail with _error
    static follow = function(_path, _facts, _error = 0)
    {
        var _me = self, _entry = { progress: 0, finals: 0, last: undefined };    // in a struct literal, self is the new struct
        events[$ _path] = _entry;
        expect(1);
        return method({ me: _me, entry: _entry, path: _path, facts: _facts, error: _error }, function(_e)
        {
            if (_e.type == GameplayClipEventType.Progress) { entry.progress++; return; }
            entry.finals++;
            entry.last = _e;
            if (facts != undefined) me.saved(path, facts, _e);
            else check(path + " fails as it should", _e.type == GameplayClipEventType.Failed && _e.error == error, _e);
            me.arrived();
        });
    };
    /// _f: { least, most (seconds), w, h, fps, bars (optional), cut (optional: milliseconds left out) }
    static saved = function(_path, _f, _e)
    {
        if (!check(_path + " is saved", _e.type == GameplayClipEventType.Saved && _e.error == 0, _e)) return;
        if (simple && _f[$ "exact"] == undefined) check(_path + " length", _e.seconds > 0 && _e.seconds < 31, _e.seconds);
        else check(_path + " length", _e.seconds >= _f.least * (slow() ? 0.5 : 1) && _e.seconds <= _f.most + (slow() ? 0.7 : 0), string(_e.seconds) + " s, want " + string(_f.least) + " to " + string(_f.most));
        if (_f.w > 0) check(_path + " size", _e.width == _f.w && _e.height == _f.h, _e);
        check(_path + " has its pictures", _e.frames >= _e.seconds * possible(_f.fps) * 0.6 && _e.frames <= _e.seconds * _f.fps + 3, string(_e.frames) + " in " + string(_e.seconds) + " s");
        check(_path + " bytes", _e.bytes > 2000);
        if (os_browser == browser_not_a_browser) check(_path + " is there", file_exists(_path));
        var _s = gameplay_clip_get_stats(), _fact = { file: _path, seconds: _e.seconds, frames: _e.frames, width: _e.width, height: _e.height, fps: _f.fps, bytes: _e.bytes,
            sound: _f[$ "sound"] ?? _s.sound, bars: _f[$ "bars"] ?? 0, cut: _f[$ "cut"] == undefined ? 0 : paused_ms, game_ms: frame_ms, longest_ms: longest_ms, simple: simple, muted: global.silent, codec: support.video_codec };
        array_push(list, _fact);
        demo_log("CLIP " + json_stringify(_fact));
    };

    // ---- steps ---------------------------------------------------------------------------------------------------------

    static step_library = function()
    {
        check("version", gameplay_clip_get_version() == "1.0.0", gameplay_clip_get_version());
        demo_log("support: " + json_stringify(support));
        check("supported", support.supported && gameplay_clip_is_supported(), support.reason);
        check("codecs have names", support.video_codec == "h264" || support.video_codec == "vp9" || support.video_codec == "vp8", support.video_codec);
        if (!support.sound) demo_log("no game sound here: " + support.sound_reason);
        if (!support.supported) step = array_length(steps);
    };
    static step_wrong_order = function()
    {
        check("not running yet", !gameplay_clip_is_running() && !gameplay_clip_is_recording());
        check_eq("stop before start", gameplay_clip_stop(), GameplayClipError.NotRunning);
        check("the error has words", gameplay_clip_last_error() != "");
        check_eq("save before start", gameplay_clip_save_last(file("no"), 5), GameplayClipError.NotRunning);
        check_eq("record before start", gameplay_clip_record_start(file("no")), GameplayClipError.NotRunning);
        check_eq("record_stop before start", gameplay_clip_record_stop(), GameplayClipError.NotRunning);
        check_eq("pause before start", gameplay_clip_set_paused(true), GameplayClipError.NotRunning);
        check_eq("clear before start", gameplay_clip_clear_buffer(), GameplayClipError.NotRunning);
        check_eq("capture before start does nothing", gameplay_clip_capture(), GameplayClipError.Ok);
        check_eq("share a file that isn't there", gameplay_clip_share("nothing.mp4", "x"), GameplayClipError.FileNotFound);
        check_eq("delete a file that isn't there", gameplay_clip_delete("nothing.mp4"), GameplayClipError.FileNotFound);
        var _s = gameplay_clip_get_stats();
        check("stats are empty", !_s.running && _s.frames_captured == 0);
        var _bad = [{ width: 640 }, { width: 10, height: 10 }, { width: 5000, height: 640 }, { frame_rate: 2 }, { frame_rate: 500 }, { buffer_seconds: -1 }, { buffer_seconds: 500 },
            { buffer_max_megabytes: 0 }, { quality: 7 }, { bitrate: 5 }, { encoder: 9 }, { sound: 4 }];
        for (var _i = 0; _i < array_length(_bad); _i++) check_eq("refused: " + json_stringify(_bad[_i]), gameplay_clip_start(options(_bad[_i])), GameplayClipError.InvalidArgument);
    };
    static step_start = function()
    {
        expect(1);
        check_eq("start", start(), GameplayClipError.Ok);
        check("running", gameplay_clip_is_running());
        check_eq("start twice", gameplay_clip_start(), GameplayClipError.AlreadyRunning);
        check_eq("save with nothing captured", gameplay_clip_save_last(file("no"), 5), GameplayClipError.NothingRecorded);
        check_eq("an empty path", gameplay_clip_save_last("", 5), GameplayClipError.InvalidArgument);
        check_eq("a folder as path", gameplay_clip_record_start("x/"), GameplayClipError.InvalidArgument);
        check_eq("negative seconds", gameplay_clip_save_last(file("no"), -1), GameplayClipError.InvalidArgument);
        hold(6.5);
    };
    static step_stats = function()
    {
        var _s = gameplay_clip_get_stats();
        demo_log("stats: " + json_stringify(_s));
        check_eq("capture works", capture_error, 0);
        check("one Started", started_events == 1, started_events);
        check("stats: running", _s.running && !_s.recording && !_s.paused);
        check("stats: size", _s.width % 16 == 0 && _s.height % 16 == 0 && min(_s.width, _s.height) <= 720 && _s.width >= 64, string(_s.width) + " x " + string(_s.height));
        check("stats: 30 pictures a second", _s.frame_rate == 30 && _s.frames_captured >= 130 * possible(30) / 30 && _s.frames_captured <= 200, _s.frames_captured);
        check("stats: they are encoded", _s.frames_encoded >= _s.frames_captured - (slow() ? 20 : 12), _s.frames_encoded);
        check("stats: few are dropped", _s.frames_dropped <= 5, _s.frames_dropped);
        check("stats: buffer", _s.buffer_seconds > 4.5 && _s.buffer_seconds < 7.5 && (_s.buffer_bytes > 10000 || simple) && _s.memory_bytes > _s.buffer_bytes, _s);
        check("stats: encoder", _s.encoder != "" && _s.video_codec == support.video_codec && _s.bitrate > 100000);
        check("stats: sound", _s.sound == support.sound, _s.sound_message);
        size_w = _s.width;
        size_h = _s.height;
    };
    static step_save = function()
    {
        check_eq("save 3 s", gameplay_clip_save_last(file("last3"), 3, follow(file("last3"), { least: 2.95, most: 4.15, w: size_w, h: size_h, fps: 30 })), GameplayClipError.Ok);
        if (!simple) check_eq("and everything, at once", gameplay_clip_save_last(file("all"), 0, follow(file("all"), { least: 5, most: 8, w: size_w, h: size_h, fps: 30 })), GameplayClipError.Ok);
        hold(0.5);
    };
    static step_record = function()
    {
        check("each had one last event", events[$ file("last3")].finals == 1 && (simple || events[$ file("all")].finals == 1));
        check_eq("record", gameplay_clip_record_start(file("record"), follow(file("record"), { exact: 1, least: 3.9, most: 4.35, w: size_w, h: size_h, fps: 30 })), GameplayClipError.Ok);
        check_eq("record twice", gameplay_clip_record_start(file("no")), GameplayClipError.AlreadyRecording);
        check("is_recording", gameplay_clip_is_recording());
        // a clip in the middle of a recording
        check_eq("save 1 s meanwhile", gameplay_clip_save_last(file("last1"), 1, follow(file("last1"), { least: 0.95, most: 2.15, w: size_w, h: size_h, fps: 30 })), GameplayClipError.Ok);
        waiting--;    // the recording's event comes after the next step
        hold(4);
    };
    static step_record_stop = function()
    {
        var _s = gameplay_clip_get_stats();
        check("stats: the recording grows", _s.recording && _s.recorded_seconds > 2 && (_s.recorded_bytes > 5000 || simple), _s);
        expect(1);
        check_eq("record_stop", gameplay_clip_record_stop(), GameplayClipError.Ok);
        check_eq("record_stop twice", gameplay_clip_record_stop(), GameplayClipError.NotRecording);
        check("is_recording no more", !gameplay_clip_is_recording());
    };
    static step_cancel = function()
    {
        check("the recording told its progress", events[$ file("record")].progress >= 2, events[$ file("record")].progress);
        check_eq("record to cancel", gameplay_clip_record_start(file("cancel"), follow(file("cancel"), undefined, GameplayClipError.Cancelled)), GameplayClipError.Ok);
        waiting--;
        hold(1);
    };
    static step_cancel_2 = function()
    {
        expect(1);
        check_eq("record_cancel", gameplay_clip_record_cancel(), GameplayClipError.Ok);
        hold(0.3);
    };
    static step_pause = function()
    {
        // not in browsers: there file_exists asks the web server and waits for it, and the clips are in memory anyway
        if (os_browser == browser_not_a_browser) check("no file is left", !file_exists(file("cancel")) && !file_exists(file("cancel") + ".part"));
        check_eq("record with a pause", gameplay_clip_record_start(file("pause"), follow(file("pause"), { exact: 1, least: 2.8, most: 3.4, w: size_w, h: size_h, fps: 30, cut: 2000 })), GameplayClipError.Ok);
        waiting--;
        hold(1.5);
    };
    static step_pause_2 = function()
    {
        check_eq("pause", gameplay_clip_set_paused(true), GameplayClipError.Ok);
        paused_at = now;
        check("stats: paused", gameplay_clip_get_stats().paused);
        hold(1);
    };
    static step_pause_save = function()
    {
        check_eq("save while paused", gameplay_clip_save_last(file("paused"), 2, follow(file("paused"), { least: 1.95, most: 3.15, w: size_w, h: size_h, fps: 30 })), GameplayClipError.Ok);
        hold(1);
    };
    static step_pause_3 = function()
    {
        check_eq("go on", gameplay_clip_set_paused(false), GameplayClipError.Ok);
        paused_ms = now - paused_at;
        hold(1.5);
    };
    static step_pause_4 = function()
    {
        expect(1);
        gameplay_clip_record_stop();
    };
    static step_clear = function()
    {
        check_eq("clear the buffer", gameplay_clip_clear_buffer(), GameplayClipError.Ok);
        check("it is empty", gameplay_clip_get_stats().buffer_seconds == 0);
        hold(1.5);
    };
    static step_clear_2 = function()
    {
        check_eq("save after clear", gameplay_clip_save_last(file("cleared"), 0, follow(file("cleared"), { least: 1.2, most: 1.9, w: size_w, h: size_h, fps: 30 })), GameplayClipError.Ok);
        if (os_browser != browser_not_a_browser) return;
        var _bad = "no_such_folder_here/x.mp4";
        check_eq("a folder that isn't there", gameplay_clip_save_last(_bad, 1, follow(_bad, undefined, GameplayClipError.FileFailed)), GameplayClipError.Ok);
    };
    static step_bad_record = function()
    {
        if (os_browser != browser_not_a_browser) return;
        var _bad = "no_such_folder_here/y.mp4";
        check_eq("record to a folder that isn't there", gameplay_clip_record_start(_bad, follow(_bad, undefined, GameplayClipError.FileFailed)), GameplayClipError.Ok);
    };
    static step_stop_open = function()
    {
        check_eq("record and don't stop", gameplay_clip_record_start(file("open"), follow(file("open"), { exact: 1, least: 1.3, most: 1.8, w: size_w, h: size_h, fps: 30, sound: support.sound })), GameplayClipError.Ok);
        waiting--;
        hold(1.5);
    };
    static step_stop_open_2 = function()
    {
        gameplay_clip_save_last(file("bye"), 1, follow(file("bye"), { least: 0.95, most: 2.15, w: size_w, h: size_h, fps: 30, sound: support.sound }));
        expect(2);    // the recording and Stopped
        check_eq("stop", gameplay_clip_stop(), GameplayClipError.Ok);
        check("not running", !gameplay_clip_is_running());
        check_eq("stop twice", gameplay_clip_stop(), GameplayClipError.NotRunning);
    };
    static step_surface = function()
    {
        check("one Stopped", stopped == 1, stopped);
        set_source(640, 480);
        expect(1);
        check_eq("a surface, small and slow", start({ width: 320, height: 240, frame_rate: 15, quality: GameplayClipQuality.Low, sound: GameplayClipSound.None }), GameplayClipError.Ok);
        hold(3);
    };
    static step_surface_2 = function()
    {
        check("no sound was asked for", !gameplay_clip_get_stats().sound);
        gameplay_clip_save_last(file("small"), 2, follow(file("small"), { least: 1.9, most: 3.2, w: 320, h: 240, fps: 15 }));
    };
    static step_restart = function()
    {
        // stop and start in one frame; another shape: bars above and below
        expect(2);
        gameplay_clip_stop();
        check_eq("start right after stop", start({ width: 360, height: 640, buffer_seconds: 3 }), GameplayClipError.Ok);
        hold(6.5);
    };
    static step_limit = function()
    {
        var _s = gameplay_clip_get_stats();
        check_eq("the size is rounded to 16", _s.width, 368);
        check("the buffer keeps 3 to 4 s", _s.buffer_seconds >= 2.9 && _s.buffer_seconds <= (slow() ? 4.9 : 4.2), _s.buffer_seconds);
        gameplay_clip_save_last(file("tall"), 0, follow(file("tall"), { least: 2.9, most: 4.3, w: _s.width, h: 640, fps: 30, bars: 1 }));
    };
    static step_fast = function()
    {
        set_source(1280, 720);
        noise = true;
        expect(2);
        gameplay_clip_stop();
        check_eq("60 pictures a second, high", start({ width: 1280, height: 720, frame_rate: 60, quality: GameplayClipQuality.High, buffer_max_megabytes: 1 }), GameplayClipError.Ok);
        hold(5);
    };
    static step_fast_2 = function()
    {
        var _s = gameplay_clip_get_stats();
        demo_log("60 fps: " + json_stringify(_s));
        if (!simple) check("the memory limit holds", _s.buffer_bytes > (slow() ? 50000 : 300000) && _s.buffer_bytes < 4 * 1048576 && _s.buffer_seconds < 4, _s);
        gameplay_clip_save_last(file("fast"), 2, follow(file("fast"), { least: 0.5, most: 3.2, w: 1280, h: 720, fps: 60 }));
    };
    static step_software = function()
    {
        expect(2);
        gameplay_clip_stop();
        stopped = 0;
        failed = undefined;
        started_events = 0;
        check_eq("the software encoder", start({ width: 640, height: 360, encoder: GameplayClipEncoder.Software }), GameplayClipError.Ok);
        hold(2.5);
    };
    static step_software_2 = function()
    {
        if (failed != undefined)
        {
            demo_log("no software encoder here: " + failed.message);
            check("a missing encoder is told once", failed.error == GameplayClipError.EncoderFailed && started_events == 0 && !gameplay_clip_is_running());
            return;
        }
        check("it is software", !gameplay_clip_get_stats().hardware);
        gameplay_clip_save_last(file("software"), 2, follow(file("software"), { least: 1.5, most: 3.2, w: 640, h: 368, fps: 30 }));
    };
    static step_hardware = function()
    {
        if (failed == undefined) { expect(1); gameplay_clip_stop(); }
        failed = undefined;
        started_events = 0;
        expect(1);
        check_eq("the hardware encoder", start({ width: 640, height: 360, encoder: GameplayClipEncoder.Hardware }), GameplayClipError.Ok);
        hold(2.5);
    };
    static step_hardware_2 = function()
    {
        if (failed != undefined)
        {
            demo_log("no hardware encoder here: " + failed.message);
            check("that is told once", failed.error == GameplayClipError.EncoderFailed && started_events == 0);
            return;
        }
        if (os_type == os_ios && !gameplay_clip_get_stats().hardware) demo_log("the simulator has no hardware encoder");
        else if (!simple) check("it is hardware", gameplay_clip_get_stats().hardware);
        gameplay_clip_save_last(file("hardware"), 2, follow(file("hardware"), { least: 1.5, most: 3.2, w: 640, h: 368, fps: 30 }));
    };
    static step_cost = function()
    {
        if (failed == undefined) { expect(1); gameplay_clip_stop(); }
        set_source(0, 0);
        noise = false;
        failed = undefined;    // a missing hardware encoder was an answer, not a fault
        expect(1);
        start();
        hold(27);
        // two seconds on, two seconds off, in turns; the first half second of each is not counted
        // the whole window and a surface of the same size take turns in the "on" parts
        cost = { from: current_time + 2000, on: { ms: 0, n: 0, worst: 0, call: 0 }, off: { ms: 0, n: 0, worst: 0, call: 0 }, surface: { ms: 0, n: 0, worst: 0, call: 0 }, last: -1 };
    };
    static cost_update = function()
    {
        var _t = current_time - cost.from;
        if (_t < 0) return;
        var _part = _t div 2000;
        if (_part >= 12) { cost_report(); return; }
        var _surface = _part % 4 == 2;
        if (_part != cost.last)
        {
            cost.last = _part;
            gameplay_clip_set_paused(_part % 2 == 1);
            if (_part % 2 == 0) set_source(_surface ? window_get_width() : 0, _surface ? window_get_height() : 0);
        }
        if (_t % 2000 < 500) return;
        var _c = _part % 2 == 1 ? cost.off : (_surface ? cost.surface : cost.on);
        _c.ms += 1000 / max(1, fps_real);
        _c.n++;
        _c.worst = max(_c.worst, delta_time / 1000);
        _c.call += global.demo_capture_us / 1000;
    };
    static cost_report = function()
    {
        var _on = cost.on, _off = cost.off, _s = gameplay_clip_get_stats();
        demo_log("COST at " + string(_s.width) + " x " + string(_s.height) + ", 30 pictures a second: a frame takes " + string_format(_on.ms / max(1, _on.n), 1, 3) + " ms with, " + string_format(_off.ms / max(1, _off.n), 1, 3)
            + " ms without recording; gameplay_clip_capture " + string_format(_on.call / max(1, _on.n), 1, 3) + " ms a frame (" + string_format(_s.capture_ms, 1, 3) + " a picture), encoder thread " + string_format(_s.encode_ms, 1, 3)
            + " ms a picture; longest frame " + string_format(_on.worst, 1, 1) + " with, " + string_format(_off.worst, 1, 1) + " without; frames " + string(_on.n) + " / " + string(_off.n) + "; memory "
            + string(round(_s.memory_bytes / 1024)) + " KB, " + string_format(_s.buffer_seconds, 1, 1) + " s in the buffer; " + _s.encoder);
        var _u = cost.surface;
        demo_log("COST with a surface of the same size: a frame takes " + string_format(_u.ms / max(1, _u.n), 1, 3) + " ms, gameplay_clip_capture " + string_format(_u.call / max(1, _u.n), 1, 3)
            + " ms a frame; longest frame " + string_format(_u.worst, 1, 1) + "; frames " + string(_u.n));
        set_source(0, 0);
        cost = undefined;
    };
    static step_after_cost = function()
    {
        check("still running after it", gameplay_clip_is_running() && failed == undefined);
        expect(1);
        gameplay_clip_stop();
    };
    static step_play = function()
    {
        if (os_type == os_linux && os_browser == browser_not_a_browser) { demo_log("GameMaker has no video player on Linux"); return; }
        check("there is a clip to play", array_length(list) > 0);
        gameplay_clip_play(file("last3"));
        video = { since: current_time, seen: false, size: 0 };
    };
    static video_update = function()
    {
        var _d = video_draw();
        if (is_array(_d) && array_length(_d) > 1 && _d[0] == 0 && surface_exists(_d[1])) { video.seen = true; video.size = surface_get_width(_d[1]); }
        if (current_time - video.since < (video.seen ? 1500 : 8000)) return;
        check("GameMaker plays the clip", video.seen, "video_get_status " + string(video_get_status()));
        if (video.seen) demo_log("video: " + string(video.size) + " wide, " + string(video_get_duration()) + " ms");
        video_close();
        video = undefined;
        hold(0.5);
    };
    static step_files = function()
    {
        check("gameplay_clip_get_url", gameplay_clip_get_url(file("last1")) != "");
        check_eq("delete", gameplay_clip_delete(file("last1")), GameplayClipError.Ok);
        if (os_browser == browser_not_a_browser) check("it is gone", !file_exists(file("last1")));
        check_eq("delete twice", gameplay_clip_delete(file("last1")), GameplayClipError.FileNotFound);
        if (os_browser == browser_not_a_browser) check_eq("download is for browsers", gameplay_clip_download(file("last3")), GameplayClipError.NotSupported);
    };
    static step_shutdown = function()
    {
        // in the middle of everything: it must end, complete the files, and tell everybody
        start();
        expect(1);
        hold(1.5);
    };
    static step_shutdown_2 = function()
    {
        gameplay_clip_record_start(file("shutdown"), follow(file("shutdown"), undefined, GameplayClipError.NothingRecorded));
        gameplay_clip_save_last(file("last"), 1, follow(file("last"), { least: 0.5, most: 2.2, w: size_w, h: size_h, fps: 30, sound: support.sound }));
        expect(1);    // Stopped
        var _t = get_timer();
        check_eq("gameplay_clip_shutdown", gameplay_clip_shutdown(), GameplayClipError.Ok);
        _t = (get_timer() - _t) / 1000;
        check("it doesn't take long", _t < 4000, _t);
        check("nothing runs", !gameplay_clip_is_running());
    };
    static step_end = function()
    {
        var _names = variable_struct_get_names(events), _ok = true;
        for (var _i = 0; _i < array_length(_names); _i++) if (events[$ _names[_i]].finals != 1) { _ok = false; demo_log(_names[_i] + " had " + string(events[$ _names[_i]].finals) + " last events"); }
        check("every file had one last event", _ok);
        demo_log("CLIPS " + string(array_length(list)));
    };
    static destroy = function()
    {
        if (gameplay_clip_is_running()) gameplay_clip_stop();
        set_source(0, 0);
        audio_stop_sound(beep.sound);
    };

    // last: a static exists only after its line has run
    size_w = 0;
    size_h = 0;
    steps = [
        step_library, step_wrong_order, step_start, step_stats, step_save, step_record, step_record_stop, step_cancel, step_cancel_2, step_pause, step_pause_2, step_pause_save,
        step_pause_3, step_pause_4, step_clear, step_clear_2, step_bad_record, step_stop_open, step_stop_open_2, step_surface, step_surface_2, step_restart, step_limit, step_fast,
        step_fast_2, step_software, step_software_2, step_hardware, step_hardware_2, step_cost, step_after_cost, step_play, step_files, step_shutdown, step_shutdown_2, step_end
    ];
    for (var _i = 0; _i < array_length(steps); _i++) steps[_i] = method(self, steps[_i]);
}
