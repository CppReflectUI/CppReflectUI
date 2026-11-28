// The only file that draws the font of text.title: the other files name it with
// lv::font_of<"text.title"> and draw nothing.

#include "design.hpp"

#include <lv/font.hpp>
#include <lv/look.hpp>

namespace {

constexpr unsigned char face_ttf[] = {
#embed "fonts/Barlow-SemiBold.ttf"
};
constexpr auto type = lv::typeface({{"Barlow", 600, face_ttf, lv::ascii_plus<"€">}});

}  // namespace

template <>
const lv::drawn_font lv::font_object<"text.title"> = lv::draw<"text.title">(type);
