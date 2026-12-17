#include <crui/crui.hpp>
#include <crui/font.hpp>

using namespace crui::units;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

// The smallest size comes first.
constexpr auto digits = crui::font<barlow_ttf>.sizes(28 * px, 20 * px);

int main() {}
