// The only file that draws the font of text.overline: the other files name it with
// crui::font_of<"text.overline"> and draw nothing.

#include "design.hpp"

#include <crui/font.hpp>
#include <crui/look.hpp>

namespace {

constexpr unsigned char face_ttf[] = {
#embed "fonts/Barlow-Bold.ttf"
};
constexpr auto type = crui::typeface({{"Barlow", 700, face_ttf, crui::ascii_plus<"·">}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.overline"> = crui::draw<"text.overline">(type);
