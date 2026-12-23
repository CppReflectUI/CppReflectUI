// A text whose colours LVGL changes when it draws them.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::group({.style = {.recolor = crui::raw(crui::rgb(0xff0000)), .recolor_opa = crui::raw(50 * crui::pct)}}, crui::label({.text = "Save"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
