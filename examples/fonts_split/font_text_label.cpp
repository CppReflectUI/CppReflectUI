// The only file that draws the font of text.label.
//! [font]
#include "design.hpp"

namespace {

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr auto type = crui::typeface({{"Barlow", 500, barlow_ttf}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.label"> = crui::draw<"text.label">(type);
//! [font]
