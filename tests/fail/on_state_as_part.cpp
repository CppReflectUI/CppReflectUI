// The state first: the message says the part comes first.
#include <crui/crui.hpp>

constexpr lv_color_t red{.blue = 0, .green = 0, .red = 200};
constexpr auto s = crui::on("pressed", "knob", {.bg_color = crui::raw(red)});

int main() {}
