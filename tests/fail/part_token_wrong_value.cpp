#include <crui/crui.hpp>
constexpr auto filled(crui::token_of<lv_color_t> auto fill) { return crui::box({.style = {.bg_color = fill}}); }
constexpr auto ui = filled(crui::raw(lv_color_t{}));  // a token, not crui::raw
