// The only file that draws the font of text.body: the other files name it with
// crui::font_of<"text.body"> and draw nothing.

#include "design.hpp"

#include <crui/font.hpp>
#include <crui/look.hpp>

namespace {

constexpr unsigned char face_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr auto type = crui::typeface({{"Barlow", 500, face_ttf, crui::ascii_plus<"€·\u00A0">}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.body"> = crui::draw<"text.body">(type);
