// The only file that draws the font of text.currency: the other files name it with
// crui::font_of<"text.currency"> and draw nothing.

#include "design.hpp"

#include <crui/font.hpp>
#include <crui/look.hpp>

namespace {

constexpr unsigned char face_ttf[] = {
#embed "fonts/Barlow-SemiBold.ttf"
};
constexpr auto type = crui::typeface({{"Barlow", 600, face_ttf, crui::ascii_plus<"€">}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.currency"> = crui::draw<"text.currency">(type);
