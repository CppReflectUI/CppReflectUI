// The list that a dropdown opens takes the font of the screen, not that of the dropdown.
#include <crui/crui.hpp>
#include <crui/font.hpp>

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

using namespace crui::units;

constexpr auto ui = crui::dropdown({.ext_click_area = 24, .options = {"mało", "dużo"}, .style = {.text_font = crui::raw(crui::font<barlow_ttf>(16 * px, crui::ascii_plus<"łż">))}});

void build(crui::obj screen) { crui::place<ui>(screen); }
