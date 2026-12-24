// A button as large as its text.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::button(crui::label({.text = "Save"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
