// A button whose text is too faint while it is pressed.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::button({.style_pressed = {.bg_color = crui::raw(crui::rgb(0x9e9e9e))}}, crui::label({.text = "Save"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
