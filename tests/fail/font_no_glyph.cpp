// Barlow has no Cyrillic letters.
#include <crui/font.hpp>
#include <crui/crui.hpp>

using namespace crui::units;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

constexpr const lv_font_t* font = crui::font<barlow_ttf>(18 * px, "\xD0\x96");

int main() {}
