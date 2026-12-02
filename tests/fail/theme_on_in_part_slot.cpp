// The same in a theme: a layer goes in .style.
#include <crui/crui.hpp>
#include <crui/theme.hpp>

constexpr lv_color_t red{.blue = 0, .green = 0, .red = 200};
constexpr auto mine = crui::theme({.slider = {.style_knob = crui::on("pressed", {.bg_color = crui::raw(red)})}});

int main() {}
