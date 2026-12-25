// A largest width that follows a state.
#include <crui/crui.hpp>

using namespace crui::units;

constinit crui::state most{crui::length(60 * px)};
constexpr auto ui = crui::button({.size = {96 * px, 48 * px}, .style = crui::style({.max_width = crui::bind(most)})}, crui::label({.text = "Save"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
