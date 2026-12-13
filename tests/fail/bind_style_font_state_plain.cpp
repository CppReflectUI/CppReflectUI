// Allowing plain style values does not let a font follow a state.
#include <crui/crui.hpp>

template <>
inline constexpr crui::config crui::cfg<crui::override>{.rules = {.raw_style_values = true}};

constinit crui::state<const lv_font_t*> face{nullptr};
constexpr auto ui = crui::label({.style = crui::style({.text_font = crui::bind(face)})});

int main() {}
