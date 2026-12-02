// The only file that draws the font of text.label.
#include "fonts_split.hpp"

namespace {

constexpr unsigned char barlow[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr auto type = crui::typeface({{"Barlow", 500, barlow}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.label"> = crui::draw<"text.label">(type);
