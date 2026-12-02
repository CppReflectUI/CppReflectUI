// The only file that draws Signal's font of text.numeral-2xl: the characters of a reading: the digits, the point, the colon, the minus, the percent sign, the degree sign and the space.
#include <crui/signal_type_design.hpp>

namespace {

constexpr unsigned char file[] = {
#embed "fonts/BarlowCondensed-Bold.ttf"
};
constexpr auto type = crui::typeface({{"Barlow Condensed", 700, file, "0123456789.:-%\xC2\xB0 "}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.numeral-2xl", crui::signal::type_design> =
    crui::draw<"text.numeral-2xl", crui::signal::type_design>(type);
