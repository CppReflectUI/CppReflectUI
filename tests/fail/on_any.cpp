// `any` selects every part or state when LVGL removes a style. A style is added for one.
#include <crui/crui.hpp>

constexpr lv_color_t red{.blue = 0, .green = 0, .red = 200};
constexpr auto s = crui::on("any", {.bg_color = crui::raw(red)});

int main() {}
