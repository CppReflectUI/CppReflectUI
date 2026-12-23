// The grey of LVGL is too faint for the text that an empty field shows.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::textarea({.placeholder_text = "Name"});

void build(crui::obj screen) { crui::place<ui>(screen); }
