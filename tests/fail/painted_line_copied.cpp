// A line is the band LVGL is drawing: a copy kept past the call would write into another.
#include <crui/crui.hpp>
#include <crui/painted.hpp>

void draw(crui::painted_line& line) { auto kept = line; }
