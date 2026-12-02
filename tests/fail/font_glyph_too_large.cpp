// The per mille sign is wider than the em: 275 px at this size.
#include <crui/font.hpp>
#include <crui/crui.hpp>

using namespace crui::units;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

constexpr const lv_font_t* font = crui::font<barlow_ttf>(250 * px, "\xE2\x80\xB0");

int main() {}
