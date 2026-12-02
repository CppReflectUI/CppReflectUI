// A layer inside a layer would need two parts or two states.
#include <crui/crui.hpp>

constexpr lv_color_t red{.blue = 0, .green = 0, .red = 200};
constexpr auto s = crui::on("knob", crui::on("pressed", {.bg_color = crui::raw(red)}));

int main() {}
