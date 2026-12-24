// The least size of what a finger presses is a number of pixels.
#include <crui/crui.hpp>

using namespace crui::units;

template <>
inline constexpr crui::length crui::touch_target<crui::override> = 10 * pct;

constexpr auto ui = crui::button({.size = {96 * px, 48 * px}});

void build(crui::obj screen) { crui::place<ui>(screen); }
