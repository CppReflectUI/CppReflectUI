// The only file that draws the font of text.overline: main.cpp names it with lv::font_of and
// draws nothing.

#include "design.hpp"

#include <lv/font.hpp>
#include <lv/look.hpp>

namespace {

constexpr unsigned char face_ttf[] = {
#embed "fonts/Barlow-Bold.ttf"
};
constexpr auto type = lv::typeface({{"Barlow", 700, face_ttf, lv::ascii_plus<"·">}});

}  // namespace

template <>
const lv::drawn_font lv::font_object<"text.overline"> = lv::draw<"text.overline">(type);
