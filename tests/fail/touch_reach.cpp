// LVGL's slider takes the finger a little beside itself, and not enough.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::group(crui::slider({.id = "volume"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
