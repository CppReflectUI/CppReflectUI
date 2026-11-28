// The only file that draws the font of text.body: the other files name it with
// lv::font_of<"text.body"> and draw nothing.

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
const lv::drawn_font lv::font_object<"text.body"> = lv::draw<"text.body">(type);
