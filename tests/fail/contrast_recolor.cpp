// A text that names its own colours.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::label({.recolor = true, .text = "a #ff0000 red# word"});

void build(crui::obj screen) { crui::place<ui>(screen); }
