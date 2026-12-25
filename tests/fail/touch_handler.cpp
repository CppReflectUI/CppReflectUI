// A box takes a press when it has a handler of one.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::group(crui::box({.id = "key", .size = {30 * px, 36 * px}, .on_clicked = [] {}}));

void build(crui::obj screen) { crui::place<ui>(screen); }
