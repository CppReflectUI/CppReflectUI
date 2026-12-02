// A font in a style comes from a typography token. One that no token names is crui::raw(...).
#include <crui/font.hpp>
#include <crui/crui.hpp>

using namespace crui::units;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

constexpr const lv_font_t* odd = crui::font<barlow_ttf>(18 * px);
constexpr auto ui = crui::label({.text = "x", .style = {.text_font = odd}});

int main() {}
