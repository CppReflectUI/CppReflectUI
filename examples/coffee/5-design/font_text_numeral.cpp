// The only file that draws the font of text.numeral: the other files name it with
// crui::font_of<"text.numeral"> and draw nothing.

#include "design.hpp"

#include <crui/font.hpp>
#include <crui/look.hpp>

namespace {

constexpr unsigned char face_ttf[] = {
#embed "fonts/BarlowCondensed-Bold.ttf"
};
constexpr auto type =
  crui::typeface({{"Barlow Condensed", 700, face_ttf, "0123456789. ABCDEFGHIJKLMNOPQRSTUVWXYZ"}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.numeral"> = crui::draw<"text.numeral">(type);
