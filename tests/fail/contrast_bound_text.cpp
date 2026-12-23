// A text colour that follows a state has no constant value.
#include <crui/crui.hpp>

using namespace crui::units;

constinit crui::state<lv_color_t> tint{crui::rgb(0x202020)};  // C API

constexpr auto ui = crui::label({.text = "Save", .style = {.text_color = crui::bind(tint)}});

void build(crui::obj screen) { crui::place<ui>(screen); }
