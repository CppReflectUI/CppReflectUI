// A font of this file, drawn for a clock.
#include <crui/crui.hpp>
#include <crui/font.hpp>

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

using namespace crui::units;

constexpr auto ui = crui::label({.text = "21%", .style = {.text_font = crui::raw(crui::font<barlow_ttf>(24 * px, "0123456789:"))}});

void build(crui::obj screen) { crui::place<ui>(screen); }
