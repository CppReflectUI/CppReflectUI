// A part of a parent that is as large as what it holds.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::group({.size = {crui::size_content, 48 * px}}, crui::button({.size = {50 * pct, 48 * px}}, crui::label({.text = "Save"})));

void build(crui::obj screen) { crui::place<ui>(screen); }
