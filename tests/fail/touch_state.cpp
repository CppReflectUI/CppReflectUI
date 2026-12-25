// A size that follows a state.
#include <crui/crui.hpp>

using namespace crui::units;

constinit crui::state wide{crui::length(60 * px)};
constexpr auto ui = crui::button({.height = 48 * px, .width = crui::bind(wide)}, crui::label({.text = "Save"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
