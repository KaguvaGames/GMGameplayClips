/// The game, in units of the screen of 720 (the GUI has the same). Without views, the room fills the application surface whatever its size
var _m = matrix_get(matrix_world);
matrix_set(matrix_world, matrix_build(0, 0, 0, 0, 0, 0, room_width / global.gui_w, room_height / global.gui_h, 1));
page.draw_game();
matrix_set(matrix_world, _m);
