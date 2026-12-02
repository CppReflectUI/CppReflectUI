#include <crui/font.hpp>
#include <crui/crui.hpp>

using namespace crui::units;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

// An extra character that the file lacks is the message of any character it lacks.
constexpr const lv_font_t* font = crui::font<barlow_ttf>(18 * px, crui::ascii_plus<"\xD0\x96">);

int main() {}
