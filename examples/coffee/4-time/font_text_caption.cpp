// The only file that draws the font of text.caption: main.cpp names it with lv::font_of and
// draws nothing.

#include "design.hpp"

#include <lv/font.hpp>
#include <lv/look.hpp>

namespace {

constexpr unsigned char face_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr auto type = lv::typeface({{"Barlow", 500, face_ttf, lv::ascii_plus<"€·\u00A0">}});

}  // namespace

template <>
const lv::drawn_font lv::font_object<"text.caption"> = lv::draw<"text.caption">(type);
