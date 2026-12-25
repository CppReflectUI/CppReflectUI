// What a row has left.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::row({.size = {320 * px, 48 * px}}, crui::button({.flex_grow = 1, .height = 48 * px}, crui::label({.text = "Save"})));

void build(crui::obj screen) { crui::place<ui>(screen); }
