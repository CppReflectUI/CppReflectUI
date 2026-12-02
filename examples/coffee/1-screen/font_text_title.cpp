// The only file that draws the font of text.title: main.cpp names it with crui::font_of and
// draws nothing.

//! [font]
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
const crui::drawn_font crui::font_object<"text.title"> = crui::draw<"text.title">(type);
//! [font]
