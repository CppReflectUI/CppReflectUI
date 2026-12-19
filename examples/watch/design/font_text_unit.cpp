// The only file that draws the font of text.unit: the other files name it with
// crui::font_of<"text.unit"> and draw nothing.

#include "design.hpp"

#include <crui/font.hpp>
#include <crui/look.hpp>

namespace {

constexpr unsigned char face_ttf[] = {
#embed "fonts/BarlowCondensed-SemiBold.ttf"
};
constexpr auto type = crui::typeface({{"Barlow Condensed", 600, face_ttf, "%°C"}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.unit"> = crui::draw<"text.unit">(type);
