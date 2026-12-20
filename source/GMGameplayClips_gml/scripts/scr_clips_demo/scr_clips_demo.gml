// GMGameplayClips demo: screen helpers, sounds, the log and the autotest.

// ---- the screen: it has the shape of the window, and is 720 units wide or high, so letters are readable on a phone --------

function demo_screen()
{
    var _w = os_browser == browser_not_a_browser ? window_get_width() : browser_width, _h = os_browser == browser_not_a_browser ? window_get_height() : browser_height;
    if (_w < 8 || _h < 8) return;
    if (os_browser != browser_not_a_browser && (window_get_width() != _w || window_get_height() != _h)) window_set_size(_w, _h);
    var _scale = min(_w, _h) / 720;
    global.gui_w = round(_w / _scale);
    global.gui_h = round(_h / _scale);
    if (_w == global.window_w && _h == global.window_h) return;
    global.window_w = _w;
    global.window_h = _h;
    surface_resize(application_surface, _w, _h);
    display_set_gui_size(global.gui_w, global.gui_h);
}

/// Text in a column of _w units. Returns where the next line starts
function demo_text(_x, _y, _w, _str, _col = c_white, _font = fnt_clips)
{
    draw_set_font(_font);
    var _line = _font == fnt_clips ? 34 : 54;
    draw_set_colour(_col);
    draw_text_ext(_x, _y, _str, _line, _w);
    draw_set_colour(c_white);
    var _h = string_height_ext(_str, _line, _w);
    draw_set_font(fnt_clips);
    return _y + max(_line, _h) + 6;
}

/// A button; true in the frame it is pressed
function demo_button(_x, _y, _w, _h, _label, _on = false, _font = fnt_clips)
{
    var _over = point_in_rectangle(device_mouse_x_to_gui(0), device_mouse_y_to_gui(0), _x, _y, _x + _w, _y + _h);
    draw_set_colour(_on ? #2F6FD0 : #30353F);
    draw_roundrect_ext(_x, _y, _x + _w, _y + _h, 16, 16, false);
    draw_set_font(_font);
    draw_set_colour(c_white);
    draw_set_halign(fa_center);
    draw_set_valign(fa_middle);
    draw_text_ext(_x + _w / 2, _y + _h / 2, _label, 30, _w - 12);
    draw_set_halign(fa_left);
    draw_set_valign(fa_top);
    draw_set_font(fnt_clips);
    return _over && mouse_check_button_pressed(mb_left) && !global.autotest;
}

function demo_bar(_x, _y, _w, _h, _value, _col)
{
    draw_set_colour(#30353F);
    demo_box(_x, _y, _x + _w, _y + _h);
    draw_set_colour(_col);
    if (_value > 0) demo_box(_x, _y, _x + _w * clamp(_value, 0, 1), _y + _h);
    draw_set_colour(c_white);
}

// ---- the log and the autotest -----------------------------------------------------------------------------------------

function demo_log(_str)
{
    show_debug_message("GMGameplayClips " + _str);
    array_push(global.demo_lines, _str);
    if (os_browser != browser_not_a_browser) return;    // there the test script reads the console
    var _name = "gmgameplayclips_autotest_log.txt", _f = array_length(global.demo_lines) == 1 ? file_text_open_write(_name) : file_text_open_append(_name);
    if (_f < 0) return;
    file_text_write_string(_f, _str);
    file_text_writeln(_f);
    file_text_close(_f);
}

function demo_screenshot(_tag)
{
    // in a browser the test script takes the picture when it sees the line in the console
    if (os_browser == browser_not_a_browser) screen_save("gmgameplayclips_autotest_" + _tag + ".png");
    else global.demo_hold = current_time + 4000;
    demo_log("screenshot " + _tag);
}

function check(_name, _good, _detail = "")
{
    if (_good) global.demo_passed++;
    else global.demo_failed++;
    demo_log((_good ? "PASS " : "FAIL ") + _name + (_good || _detail == "" ? "" : ": " + string(_detail)));
    return _good;
}
function check_eq(_name, _got, _want) { return check(_name, _got == _want, "got " + string(_got) + ", want " + string(_want)); }

/// Autotest: the next page, or the end
function demo_next()
{
    var _n = global.demo_page + 1;
    if (_n < array_length(global.demo_pages))
    {
        global.demo_go = _n;
        return;
    }
    global.autotest = false;
    demo_log("done RESULT=" + (global.demo_failed == 0 ? "PASS" : "FAIL") + " passed=" + string(global.demo_passed) + " failed=" + string(global.demo_failed));
    if (os_browser == browser_not_a_browser) game_end();
}

/// A filled rectangle. Not draw_rectangle: in the iOS simulator, one that follows a circle is full of holes
function demo_box(_x1, _y1, _x2, _y2)
{
    var _y = (_y1 + _y2) / 2;
    if (_x2 > _x1 && _y2 > _y1) draw_line_width(_x1, _y, _x2, _y, _y2 - _y1);
}

// ---- sounds made here: the demo has no sound files ---------------------------------------------------------------------

/// _make(t) gives the sample (-1 to 1) at t seconds
function demo_sound(_seconds, _make)
{
    var _rate = 48000, _n = floor(_seconds * _rate);
    if (os_browser != browser_not_a_browser)
    {
        // GameMaker's web player (2024.14.4) plays only buffer_u8 right: buffer_s16 comes out moved down by one, and cut off there
        var _u = buffer_create(_n, buffer_fixed, 1);
        for (var _i = 0; _i < _n; _i++) buffer_write(_u, buffer_u8, round(clamp(_make(_i / _rate), -1, 1) * 125) + 128);
        return { buffer: _u, sound: audio_create_buffer_sound(_u, buffer_u8, _rate, 0, _n, audio_mono) };
    }
    var _b = buffer_create(_n * 2, buffer_fixed, 2);
    for (var _i = 0; _i < _n; _i++) buffer_write(_b, buffer_s16, round(clamp(_make(_i / _rate), -1, 1) * 32000));
    buffer_set_used_size(_b, _n * 2);
    return { buffer: _b, sound: audio_create_buffer_sound(_b, buffer_s16, _rate, 0, _n * 2, audio_mono) };
}

/// A soft bell
function demo_bell(_hz)
{
    return demo_sound(0.35, method({ hz: _hz }, function(_t) { return 0.35 * exp(-_t * 12) * (sin(2 * pi * hz * _t) + 0.4 * sin(4 * pi * hz * _t)) * min(1, _t * 400); }));
}

// ---- the picture of the self-test: an independent program reads it back from the videos (tools/check_clips.py) ----------------

/// Four colours, a row of cells that says the time in milliseconds, a flash, and something that moves
function demo_scene(_w, _h, _ms, _flash)
{
    var _cw = ceil(_w / 2), _ch = ceil(_h / 2);
    demo_fill(0, 0, _cw, _ch, make_colour_rgb(200, 40, 40));
    demo_fill(_cw, 0, _w, _ch, make_colour_rgb(40, 180, 60));
    demo_fill(0, _ch, _cw, _h, make_colour_rgb(40, 70, 200));
    demo_fill(_cw, _ch, _w, _h, make_colour_rgb(220, 210, 60));
    // 26 cells: white, black, then 24 bits, the highest first
    var _c = _w / 26;
    for (var _i = 0; _i < 26; _i++)
    {
        var _on = _i == 0 ? 1 : (_i == 1 ? 0 : ((_ms >> (25 - _i)) & 1));
        demo_fill(_i * _c, _h * 0.44, (_i + 1) * _c, _h * 0.56, _on ? c_white : c_black);
    }
    demo_fill(_w * 0.42, _h * 0.08, _w * 0.58, _h * 0.3, _flash ? c_white : c_black);
    var _a = _ms / 700;
    draw_set_colour(c_aqua);
    draw_circle(_w * (0.5 + 0.2 * cos(_a)), _h * (0.78 + 0.08 * sin(_a * 1.7)), _h * 0.05, false);
    draw_set_colour(c_white);
}

function demo_fill(_x1, _y1, _x2, _y2, _col)
{
    draw_set_colour(_col);
    draw_primitive_begin(pr_trianglestrip);
    draw_vertex(_x1, _y1);
    draw_vertex(_x2, _y1);
    draw_vertex(_x1, _y2);
    draw_vertex(_x2, _y2);
    draw_primitive_end();
    draw_set_colour(c_white);
}
