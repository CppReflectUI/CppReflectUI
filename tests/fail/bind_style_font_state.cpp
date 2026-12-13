// A font in a style follows a crui::scaled_font, not a state of a font.
#include <crui/crui.hpp>

constinit crui::state<const lv_font_t*> face{nullptr};
constexpr auto ui = crui::label({.style = crui::style({.text_font = crui::bind(face)})});

int main() {}
