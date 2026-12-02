// A layer names its own part and state, so it goes in .style, not in .style_knob.
#include <crui/crui.hpp>

constexpr lv_color_t red{.blue = 0, .green = 0, .red = 200};
constexpr auto ui = crui::slider({.style_knob = crui::on("pressed", {.bg_color = crui::raw(red)})});

void f(crui::obj screen) { crui::mount<ui>(screen); }
