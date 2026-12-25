// The only file that draws the font of text.small: the sixteen characters of the same Barlow that its token names.
#include "fonts_split.hpp"

namespace {

constexpr unsigned char barlow[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr auto type = crui::typeface({{"Barlow", 500, barlow}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.small"> = crui::draw<"text.small">(type);
