// Only a font property follows a font.
#include <crui/crui.hpp>
#include <crui/scaled_font.hpp>

using namespace crui::units;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

constinit crui::scaled_font title{barlow_ttf, crui::raw(20 * px)};
constexpr auto ui = crui::label({.style = {.radius = crui::bind(title)}});

int main() {}
