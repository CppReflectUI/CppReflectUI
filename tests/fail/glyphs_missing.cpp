// A character that LVGL's own font does not have.
#include <crui/crui.hpp>

constexpr auto ui = crui::label({.text = "Piątek"});

void build(crui::obj screen) { crui::place<ui>(screen); }
