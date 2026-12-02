// Two parts: the second name must be a state.
#include <crui/crui.hpp>

constexpr lv_color_t red{.blue = 0, .green = 0, .red = 200};
constexpr auto s = crui::on("knob", "indicator", {.bg_color = crui::raw(red)});

int main() {}
