// A text that may lie on a sibling, whose ground does not suit it.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::group(
  crui::group({.size = {50 * px, 50 * px}, .style = {.bg_color = crui::raw(crui::rgb(0x202020)), .bg_opa = crui::raw(100 * crui::pct)}}),
  crui::label({.align = "center", .text = "Berlin"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
