// A font that the device draws.
#include <crui/crui.hpp>
#include <crui/scaled_font.hpp>

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

using namespace crui::units;

constinit crui::scaled_font growing{barlow_ttf, crui::raw(24 * px)};

constexpr auto ui = crui::label({.text = "Save", .style = crui::style({.text_font = crui::bind(growing)})});

void build(crui::obj screen) { crui::place<ui>(screen); }
