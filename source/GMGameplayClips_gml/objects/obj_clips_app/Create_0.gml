/// The demo: tabs at the top, one page (scr_clips_pages) below
global.demo_lines = [];
global.demo_passed = 0;
global.demo_failed = 0;
global.demo_hold = 0;       // a browser is being photographed until then
global.demo_go = -1;
global.demo_capture_us = 0; // what gameplay_clip_capture took in this frame
global.demo_capture_set = false;
global.window_w = 0;
global.window_h = 0;
global.gui_w = 1280;
global.gui_h = 720;
global.autotest = environment_get_variable("GMGAMEPLAYCLIPS_AUTOTEST") != "" || os_get_config() == "Autotest";    // phones have no environment variables
for (var _i = 0; _i <= parameter_count(); _i++) if (string_pos("autotest", parameter_string(_i)) > 0) global.autotest = true;
// Silent: nothing is heard (tests on real phones). The game's sound is still recorded, at volume 0, so the videos get a silent sound track
global.silent = environment_get_variable("GMGAMEPLAYCLIPS_SILENT") != "" || false;    // phone builds: the build script makes this true
if (global.silent) audio_master_gain(0);
exception_unhandled_handler(function(_e)
{
    demo_log("GML ERROR " + string(_e[$ "longMessage"]) + " " + string(_e));
    demo_log("done RESULT=FAIL");
    return 0;
});
demo_log("GMGameplayClips " + gameplay_clip_get_version() + ", os_type " + string(os_type));
demo_screen();
global.demo_pages = [
    { title: "Game", make: function() { return new GamePage(); } },
    { title: "Test", make: function() { return new TestPage(); } }
];
global.demo_page = 0;
page = global.demo_pages[0].make();
page_time = 0;
