// GMGameplayClips demo: its pages. A page has update(), draw_game() (what is recorded), draw(x, y, w, h), capture() and destroy()

/// A small game: catch the stars. Ten in a row: the last seconds are saved by themselves
function GamePage() constructor
{
    x = 0;
    y = 0;
    stars = [];
    sparks = [];
    row = 0;
    best = 0;
    next_star = 0;
    time = 0;
    message = "";
    message_time = 0;
    file = "";
    number = 0;
    playing = false;
    bells = [];
    for (var _i = 0; _i < 8; _i++) array_push(bells, demo_bell(440 * power(2, [0, 2, 4, 7, 9, 12, 14, 16][_i] / 12)));
    shots = 0;

    var _o = new GameplayClipOptions();
    _o.buffer_seconds = 15;
    say(gameplay_clip_start(_o, method(self, function(_e)
    {
        if (_e.type == GameplayClipEventType.Failed) say_text("The recorder stopped: " + _e.message);
    })), "");

    static say_text = function(_text) { message = _text; message_time = 4; };
    static say = function(_result, _text) { if (_result != GameplayClipError.Ok) say_text(gameplay_clip_last_error()); else if (_text != "") say_text(_text); };
    static on_file = function(_e)
    {
        if (_e.type == GameplayClipEventType.Saved)
        {
            file = _e.path;
            say_text("Saved: " + string_format(_e.seconds, 1, 1) + " s, " + string(round(_e.bytes / 1024)) + " KB");
        }
        else if (_e.type == GameplayClipEventType.Failed) say_text("Not saved: " + _e.message);
    };
    static save = function() { say(gameplay_clip_save_last("clip" + string(++number) + ".mp4", 15, method(self, on_file)), "Saving the last 15 seconds..."); };
    static record = function()
    {
        if (gameplay_clip_is_recording()) say(gameplay_clip_record_stop(), "");
        else say(gameplay_clip_record_start("recording" + string(++number) + ".mp4", method(self, on_file)), "Recording...");
    };

    static update = function()
    {
        var _dt = min(delta_time / 1000000, 0.1), _w = global.gui_w, _h = global.gui_h;
        message_time = max(0, message_time - _dt);
        if (playing) return;
        time += _dt;
        if (global.autotest)
        {
            // plays by itself: goes where the lowest star falls
            var _aim = undefined;
            for (var _i = 0; _i < array_length(stars); _i++) if (_aim == undefined || stars[_i].y > _aim.y) _aim = stars[_i];
            if (_aim != undefined) x = lerp(x, _aim.x, 1 - power(0.0005, _dt));
        }
        else x = device_mouse_x_to_gui(0);
        x = clamp(x, 60, _w - 60);
        y = _h - 110;
        next_star -= _dt;
        if (next_star <= 0)
        {
            next_star = 0.6;
            array_push(stars, { x: random_range(80, _w - 80), y: 80, turn: random(360), col: choose(#FFD34D, #7FE0FF, #FF8FB5) });
        }
        for (var _i = array_length(stars) - 1; _i >= 0; _i--)
        {
            var _s = stars[_i];
            _s.y += 260 * _dt;
            _s.turn += 120 * _dt;
            if (abs(_s.x - x) < 90 && abs(_s.y - y) < 30)
            {
                audio_play_sound(bells[row % 8].sound, 5, false);
                row++;
                best = max(best, row);
                for (var _k = 0; _k < 12; _k++) array_push(sparks, { x: _s.x, y: _s.y, a: _k * 30, t: 0, col: _s.col });
                array_delete(stars, _i, 1);
                if (row % 10 == 0) save();
            }
            else if (_s.y > _h + 30)
            {
                row = 0;
                array_delete(stars, _i, 1);
            }
        }
        for (var _i = array_length(sparks) - 1; _i >= 0; _i--)
        {
            sparks[_i].t += _dt * 2;
            if (sparks[_i].t > 1) array_delete(sparks, _i, 1);
        }
        if (!global.autotest) return;
        if (shots == 0 && time > 7 && file != "") { shots++; demo_screenshot("game"); }
        if (shots == 1 && time > 9) { shots++; play(); }
    };

    static play = function()
    {
        if (file == "") { say_text("Save a clip first"); return; }
        playing = !playing;
        gameplay_clip_set_paused(playing);
        if (playing) { gameplay_clip_play(file); play_since = current_time; }
        else video_close();
    };

    /// The game itself, in the application surface: that is what the clips show
    static draw_game = function()
    {
        var _w = global.gui_w, _h = global.gui_h;
        draw_rectangle_colour(0, 0, _w, _h, #101B3A, #101B3A, #4A2A66, #4A2A66, false);
        for (var _i = 0; _i < 60; _i++) draw_circle_colour((_i * 197) % _w, (_i * 131 + time * (10 + _i % 5 * 6)) % _h, 1 + _i % 3, #8FA5D8, #8FA5D8, false);
        for (var _i = 0; _i < array_length(stars); _i++) star(stars[_i].x, stars[_i].y, 26, stars[_i].turn, stars[_i].col);
        for (var _i = 0; _i < array_length(sparks); _i++)
        {
            var _s = sparks[_i], _d = 20 + 70 * _s.t;
            draw_set_alpha(1 - _s.t);
            star(_s.x + lengthdir_x(_d, _s.a), _s.y + lengthdir_y(_d, _s.a), 8, 0, _s.col);
            draw_set_alpha(1);
        }
        draw_set_colour(#F2F4FF);
        draw_roundrect_ext(x - 80, y - 14, x + 80, y + 14, 28, 28, false);
        draw_set_colour(#FF7A59);
        draw_roundrect_ext(x - 60, y - 6, x + 60, y + 6, 12, 12, false);
        draw_set_colour(c_white);
        draw_set_font(fnt_clips_big);
        draw_set_halign(fa_center);
        draw_text(_w / 2, 96, string(row) + " in a row");
        draw_set_halign(fa_left);
        draw_set_font(fnt_clips);
    };
    static star = function(_x, _y, _r, _turn, _col)
    {
        draw_set_colour(_col);
        draw_primitive_begin(pr_trianglefan);
        draw_vertex(_x, _y);
        for (var _i = 0; _i <= 10; _i++)
        {
            var _d = _i % 2 == 0 ? _r : _r * 0.45;
            draw_vertex(_x + lengthdir_x(_d, _turn + _i * 36), _y + lengthdir_y(_d, _turn + _i * 36));
        }
        draw_primitive_end();
        draw_set_colour(c_white);
    };

    static draw = function(_x, _y, _w, _h)
    {
        var _s = gameplay_clip_get_stats(), _rec = gameplay_clip_is_recording();
        if (playing)
        {
            var _v = video_draw(), _ph = _h - 120;
            demo_box(0, 84, global.gui_w, global.gui_h);
            draw_clear_alpha(#14171D, 1);
            if (is_array(_v) && _v[0] == 0 && surface_exists(_v[1]))
            {
                var _k = min(_w / surface_get_width(_v[1]), _ph / surface_get_height(_v[1])), _vw = surface_get_width(_v[1]) * _k;
                draw_surface_stretched(_v[1], _x + (_w - _vw) / 2, _y, _vw, surface_get_height(_v[1]) * _k);
            }
            if (demo_button(_x, global.gui_h - 100, 260, 80, "Back to the game")) play();
            if (demo_button(_x + 280, global.gui_h - 100, 200, 80, "Share")) say(gameplay_clip_share(file, "Look at this!", method(self, function(_e) { if (_e.type == GameplayClipEventType.Failed) say_text(_e.message); })), "");
            if (os_browser != browser_not_a_browser && demo_button(_x + 500, global.gui_h - 100, 200, 80, "Download")) say(gameplay_clip_download(file), "");
            if (global.autotest && current_time - play_since > 3000)
            {
                if (shots == 2) { shots++; demo_screenshot("playback"); }
                else { play(); demo_next(); }
            }
            return;
        }
        var _bw = (_w - 40) / 3;
        if (demo_button(_x, global.gui_h - 84, _bw, 70, "Save the last 15 s")) save();
        if (demo_button(_x + _bw + 20, global.gui_h - 84, _bw, 70, _rec ? "Stop recording" : "Record", _rec)) record();
        if (demo_button(_x + 2 * (_bw + 20), global.gui_h - 84, _bw, 70, "Play the clip")) play();
        draw_set_colour(_rec ? #FF5A5A : #9FB0D8);
        draw_text(_x, _y, (_rec ? "REC " + string_format(_s.recorded_seconds, 1, 1) + " s   " : "") + "buffer " + string_format(_s.buffer_seconds, 1, 1) + " s, " + string(round(_s.memory_bytes / 1024)) + " KB   "
            + string_format(_s.capture_ms, 1, 2) + " ms a picture");
        draw_set_colour(c_white);
        if (message_time > 0)
        {
            draw_set_halign(fa_center);
            draw_set_colour(#FFE08A);
            draw_text(global.gui_w / 2, _y + 130, message);
            draw_set_colour(c_white);
            draw_set_halign(fa_left);
        }
    };
    /// Only the application surface: the buttons and tabs are not in the video
    static capture = function() { gameplay_clip_capture(application_surface); };
    static destroy = function()
    {
        if (playing) video_close();
        if (gameplay_clip_is_running()) gameplay_clip_stop();
    };
}

function TestPage() constructor
{
    checks = undefined;
    finished = false;
    static update = function()
    {
        if (checks == undefined)
        {
            if (!global.autotest) return;
            checks = new ClipsChecks();
        }
        if (finished) return;
        checks.update();
        if (!checks.done) return;
        finished = true;
        if (global.autotest) { demo_screenshot("tests"); demo_next(); }
    };
    static draw_game = function() {};
    static is_busy = function() { return checks != undefined && !finished; };
    static draw = function(_x, _y, _w, _h)
    {
        if (is_busy())
        {
            checks.draw_scene(global.gui_w, global.gui_h);
            return;
        }
        if (checks == undefined)
        {
            _y = demo_text(_x, _y, _w, "Every function is tried, with a picture and beeps that another program can check in the videos, and the cost of recording is measured. It takes two minutes.", c_ltgray);
            if (demo_button(_x, _y + 10, 360, 90, "Start")) checks = new ClipsChecks();
            return;
        }
        _y = demo_text(_x, _y, _w, "Finished: " + string(global.demo_passed) + " passed, " + string(global.demo_failed) + " failed", global.demo_failed > 0 ? c_red : #4CD07D);
        var _rows = max(1, floor((global.gui_h - _y - 10) / 34)), _n = array_length(global.demo_lines);
        for (var _i = max(0, _n - _rows); _i < _n; _i++)
        {
            var _l = global.demo_lines[_i];
            draw_set_colour(string_pos("FAIL", _l) == 1 ? c_red : c_ltgray);
            draw_text(_x, _y, string_copy(_l, 1, floor(_w / 13)));
            _y += 34;
        }
        draw_set_colour(c_white);
    };
    static capture = function() { if (is_busy()) checks.capture(); };
    static destroy = function() { if (checks != undefined) checks.destroy(); };
}
