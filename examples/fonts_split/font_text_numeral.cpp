// The only file that draws the font of text.numeral: the digits and the colon of a clock.
#include "design.hpp"

namespace {

constexpr unsigned char condensed_ttf[] = {
#embed "fonts/BarlowCondensed-SemiBold.ttf"
};
constexpr auto type = crui::typeface({{"Barlow Condensed", 600, condensed_ttf}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.numeral"> = crui::draw<"text.numeral">(type);
