// A text on a ground that is stated as two colours is checked on both and on all between them.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::label({.text = "Sunset", .style = crui::style({.text_color = crui::raw(crui::rgb(0xffffff))}) |
  crui::text_ground(crui::raw(crui::rgb(0x202020)), crui::raw(crui::rgb(0x808080)))});

void build(crui::obj screen) { crui::place<ui>(screen); }
