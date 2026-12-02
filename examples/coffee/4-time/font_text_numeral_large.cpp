// The only file that draws the font of text.numeral-large: main.cpp names it with crui::font_of and
// draws nothing.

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
const crui::drawn_font crui::font_object<"text.numeral-large"> =
  crui::draw<"text.numeral-large">(type);
