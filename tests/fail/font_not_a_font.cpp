// The embedded file is not a font.
#include <crui/font.hpp>
#include <crui/crui.hpp>

using namespace crui::units;

constexpr unsigned char text[] = {'n', 'o', 't', ' ', 'a', ' ', 'f', 'o', 'n', 't', '.', '.', '.'};
constexpr const lv_font_t* font = crui::font<text>(18 * px);

int main() {}
