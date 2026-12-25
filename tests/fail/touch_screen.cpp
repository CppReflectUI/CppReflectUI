// A part of the screen, whose size the compiler does not know.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::group(crui::button({.size = {50 * pct, 48 * px}}, crui::label({.text = "Save"})));

void build(crui::obj screen) { crui::place<ui>(screen); }
