// One name that is neither a part nor a state: the message lists both.
#include <crui/crui.hpp>

constexpr lv_color_t red{.blue = 0, .green = 0, .red = 200};
constexpr auto s = crui::on("knop", {.bg_color = crui::raw(red)});

int main() {}
