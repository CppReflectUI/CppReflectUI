// A key that a finger misses.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::button({.size = {96 * px, 40 * px}}, crui::label({.text = "Save"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
