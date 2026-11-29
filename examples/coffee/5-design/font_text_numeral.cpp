// The only file that draws the font of text.numeral: the other files name it with
// lv::font_of<"text.numeral"> and draw nothing.

#include "design.hpp"

#include <lv/font.hpp>
#include <lv/look.hpp>

namespace {

constexpr unsigned char face_ttf[] = {
#embed "fonts/BarlowCondensed-Bold.ttf"
};
constexpr auto type =
  lv::typeface({{"Barlow Condensed", 700, face_ttf, "0123456789. ABCDEFGHIJKLMNOPQRSTUVWXYZ"}});

}  // namespace

template <>
const lv::drawn_font lv::font_object<"text.numeral"> = lv::draw<"text.numeral">(type);
