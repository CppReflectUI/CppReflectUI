// A size without a token and without crui::raw.
#include <crui/crui.hpp>
#include <crui/scaled_font.hpp>

using namespace crui::units;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

constinit crui::scaled_font title{barlow_ttf, 20 * px};

int main() {}
