// A theme is a constant; a font that is drawn on the device is not.
#include <crui/crui.hpp>
#include <crui/scaled_font.hpp>
#include <crui/theme.hpp>

using namespace crui::units;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

constinit crui::scaled_font title{barlow_ttf, crui::raw(20 * px)};
constexpr auto mine = crui::theme({.label = {.style = {.text_font = crui::bind(title)}}});

int main() {}
