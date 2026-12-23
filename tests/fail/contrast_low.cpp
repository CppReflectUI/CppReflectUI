// A text that is too faint for its ground.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::group({.style = {.bg_color = crui::raw(crui::rgb(0xffffff)), .bg_opa = crui::raw(100 * crui::pct)}},
  crui::label({.text = "Save", .style = {.text_color = crui::raw(crui::rgb(0x888888))}}));

void build(crui::obj screen) { crui::place<ui>(screen); }
