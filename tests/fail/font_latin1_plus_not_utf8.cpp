#include <crui/font.hpp>
#include <crui/crui.hpp>

using namespace crui::units;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

// The extra characters are UTF-8 text: a byte of a cut character is refused.
constexpr const lv_font_t* font = crui::font<barlow_ttf>(10 * px, crui::latin1_plus<"a\xE2\x82">);

int main() {}
