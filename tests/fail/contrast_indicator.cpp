// A text on a slider, whose indicator moves under it.
#include <crui/crui.hpp>

constexpr auto ui = crui::slider({.value = {40, false}}, crui::label({.align = "center", .text = "Volume"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
