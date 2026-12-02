#include <crui/font.hpp>
#include <crui/crui.hpp>

using namespace crui::units;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

constexpr const lv_font_t* font = crui::font<barlow_ttf>(300 * px);

int main() {}
