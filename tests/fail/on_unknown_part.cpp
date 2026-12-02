// A part with a typo: the message lists the parts.
#include <crui/crui.hpp>

constexpr lv_color_t red{.blue = 0, .green = 0, .red = 200};
constexpr auto s = crui::on("knop", "pressed", {.bg_color = crui::raw(red)});

int main() {}
