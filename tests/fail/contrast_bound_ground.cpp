// A ground that follows a state has no constant value.
#include <crui/crui.hpp>

using namespace crui::units;

constinit crui::state<lv_color_t> tint{crui::rgb(0xffffff)};  // C API

constexpr auto ui = crui::group({.style = {.bg_color = crui::bind(tint), .bg_opa = crui::raw(100 * crui::pct)}}, crui::label({.text = "Save"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
