/// Draw GUI End: the picture is complete
var _t = get_timer();
global.demo_capture_set = false;
page.capture();
if (!global.demo_capture_set) global.demo_capture_us = get_timer() - _t;
