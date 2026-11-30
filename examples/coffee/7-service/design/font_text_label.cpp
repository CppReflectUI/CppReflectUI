// The only file that draws the font of text.label: the other files name it with
// lv::font_of<"text.label"> and draw nothing.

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
const lv::drawn_font lv::font_object<"text.label"> = lv::draw<"text.label">(type);
