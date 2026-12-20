// GMGameplayClips: helpers in GML. Part of the extension: copy this script and the shader shd_clips_pack together with GMGameplayClips_API.

/// @func gameplay_clip_capture([surface])
/// @desc Gives the recorder the game's picture. Call it once in every frame: it only does something when a picture is due.
///       Without a surface, in Draw GUI End: the whole window, as the player sees it.
///       With a surface (application_surface, or one of your own), in any Draw event: only that. So buttons and menus stay out of the video.
/// @param {Id.Surface} _surface
/// @returns {Real} GameplayClipError: Ok, also when no picture was due
function gameplay_clip_capture(_surface = -1)
{
    var _t = get_timer(), _s = __gameplay_clip_tools(), _screen = _surface == -1;
    if (!_screen && !surface_exists(_surface)) return GameplayClipError.InvalidArgument;
    var _sw, _sh;
    if (_screen)
    {
        _sw = window_get_width();
        _sh = window_get_height();
    }
    else
    {
        _sw = surface_get_width(_surface);
        _sh = surface_get_height(_surface);
    }
    var _due = gameplay_clip_core_frame_due(_sw, _sh, _screen ? 1 : 0);
    if (_due <= 0)
    {
        // the recorder is off: the memory goes back to the graphics card after a while
        if (_s.packed != -1 && ++_s.idle > 600 && !gameplay_clip_is_running()) __gameplay_clip_tools_free(_s);
        return GameplayClipError.Ok;
    }
    _s.idle = 0;
    draw_flush();
    if (_due == 3)    // a browser's canvas
    {
        __gameplay_clip_tools_draw_now();
        return gameplay_clip_core_frame_add(get_timer() - _t);
    }
    if (_due == 1)    // the system's own way: no conversion needed
    {
        if (!_screen) surface_set_target(_surface);
        __gameplay_clip_tools_draw_now();
        var _r = gameplay_clip_core_frame_add(get_timer() - _t);
        if (!_screen) surface_reset_target();
        return _r;
    }

    if (!_s.graphics) __gameplay_clip_tools_graphics(_s);
    var _size = gameplay_clip_core_frame_size(), _w = _size div 65536, _h = _size mod 65536, _pw = _w div 4, _ph = (_h * 3) div 2;
    var _shader = shader_current(), _world = matrix_get(matrix_world), _flip = 0;
    gpu_push_state();
    gpu_set_blendenable(false);
    gpu_set_alphatestenable(false);
    gpu_set_ztestenable(false);
    gpu_set_zwriteenable(false);
    gpu_set_cullmode(cull_noculling);
    gpu_set_colourwriteenable(true, true, true, true);
    gpu_set_fog(false, c_black, 0, 1);
    matrix_set(matrix_world, _s.still);
    var _result = GameplayClipError.Ok;
    if (_screen)
    {
        _result = gameplay_clip_core_copy_screen(0, _sw, _sh);
        if (_result > 0)
        {
            _s.copy = __gameplay_clip_tools_surface(_s.copy, _sw, _sh);
            surface_set_target(_s.copy);
            _result = gameplay_clip_core_copy_screen(1, _sw, _sh);
            surface_reset_target();
            _flip = _result == 2 ? 1 : 0;
            _surface = _s.copy;
        }
    }
    if (_result >= 0)
    {
        // The graphics card turns the picture into what video encoders want (NV12), four bytes to a pixel: 1.5 bytes a pixel come back instead of 4
        _s.packed = __gameplay_clip_tools_surface(_s.packed, _pw, _ph);
        surface_set_target(_s.packed);
        var _fx = 1, _fy = 1, _shape = (_sw * _h) / (_sh * _w);    // how much wider the source is
        if (_shape > 1.02) _fy = _shape;
        else if (_shape < 0.98) _fx = 1 / _shape;
        gpu_set_tex_filter(true);
        gpu_set_tex_repeat(false);
        shader_set(shd_clips_pack);
        shader_set_uniform_f(_s.u_size, _w, _h);
        shader_set_uniform_f(_s.u_packed, _pw, _ph);
        shader_set_uniform_f(_s.u_fit, _fx, _fy);
        shader_set_uniform_f(_s.u_turn, _flip, gameplay_clip_core_frame_swapped());
        draw_surface_stretched_ext(_surface, 0, 0, _pw, _ph, c_white, 1);
        if (_shader == -1) shader_reset();
        else shader_set(_shader);
        draw_flush();
        __gameplay_clip_tools_draw_now();
        _result = gameplay_clip_core_frame_add(get_timer() - _t);
        surface_reset_target();
    }
    matrix_set(matrix_world, _world);
    gpu_pop_state();
    return _result;
}

/// @func gameplay_clip_play(path)
/// @desc Plays a clip with GameMaker's own video functions: then draw video_draw()[1] every frame, as for any video.
///       Not on Linux, where GameMaker has no video player.
/// @param {String} _path
function gameplay_clip_play(_path)
{
    video_open(gameplay_clip_get_url(_path));
}

/// @ignore
function __gameplay_clip_tools()
{
    static _s = {
        packed: -1, copy: -1, idle: 0, graphics: false, still: matrix_build_identity(),
        u_size: shader_get_uniform(shd_clips_pack, "u_size"), u_packed: shader_get_uniform(shd_clips_pack, "u_packed"),
        u_fit: shader_get_uniform(shd_clips_pack, "u_fit"), u_turn: shader_get_uniform(shd_clips_pack, "u_turn")
    };
    return _s;
}

/// @ignore HTML5 collects the draws of a frame and draws them later, and draw_flush doesn't change that there. Freeing a surface does
function __gameplay_clip_tools_draw_now()
{
    if (os_browser != browser_not_a_browser) surface_free(surface_create(1, 1));
}

/// @ignore Windows: the recorder uses the same Direct3D device as the game
function __gameplay_clip_tools_graphics(_s)
{
    if (os_type == os_windows && os_browser == browser_not_a_browser)
    {
        var _info = os_get_info(), _device = _info[? "video_d3d11_device"], _context = _info[? "video_d3d11_context"];
        ds_map_destroy(_info);
        if (is_undefined(_device) || is_undefined(_context)) return;
        if (gameplay_clip_core_set_graphics(real(int64(_device)), real(int64(_context))) != GameplayClipError.Ok) return;
    }
    _s.graphics = true;
}

/// @ignore
function __gameplay_clip_tools_surface(_surface, _w, _h)
{
    if (surface_exists(_surface))
    {
        if (surface_get_width(_surface) == _w && surface_get_height(_surface) == _h) return _surface;
        surface_free(_surface);
    }
    var _depth = surface_get_depth_disable();
    surface_depth_disable(true);
    _surface = surface_create(_w, _h);
    surface_depth_disable(_depth);
    return _surface;
}

/// @ignore
function __gameplay_clip_tools_free(_s)
{
    if (surface_exists(_s.packed)) surface_free(_s.packed);
    if (surface_exists(_s.copy)) surface_free(_s.copy);
    _s.packed = -1;
    _s.copy = -1;
    _s.idle = 0;
}

/// @ignore GMGameplayClips_API writes its texts with this: in a browser, string_byte_length and buffer_write disagree about emoji
function __gameplay_clip_put_text(_buffer, _text)
{
    if (os_browser == browser_not_a_browser)
    {
        buffer_write(_buffer, buffer_u32, string_byte_length(_text));
        buffer_write(_buffer, buffer_string, _text);
        return;
    }
    var _start = buffer_tell(_buffer);
    buffer_write(_buffer, buffer_u32, 0);
    buffer_write(_buffer, buffer_string, _text);
    buffer_poke(_buffer, _start, buffer_u32, buffer_tell(_buffer) - _start - 5);
}

// Relative file names belong to the save folder
gameplay_clip_core_set_folder(game_save_id);
