// An OpenType file with CFF outlines (.otf) has no glyf table.
#include <crui/font.hpp>
#include <crui/crui.hpp>

using namespace crui::units;

constexpr unsigned char otf[] = {'O', 'T', 'T', 'O', 0, 0, 0, 0, 0, 0, 0, 0};
constexpr const lv_font_t* font = crui::font<otf>(18 * px);

int main() {}
