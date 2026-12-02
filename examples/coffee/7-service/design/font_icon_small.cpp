// The only file that draws the font of icon.small: the other files name it with
// crui::font_of<"icon.small"> and draw nothing.

#include "design.hpp"

#include <crui/font.hpp>
#include <crui/icons.hpp>
#include <crui/icons_font.hpp>
#include <crui/look.hpp>

namespace {

constexpr auto type = crui::typeface(
  {{"Phosphor",
    700,
    crui::icons::phosphor_bold_ttf,
    crui::glyphs<"caret-left", "caret-right", "check", "minus", "plus">}}
);

}  // namespace

template <>
const crui::drawn_font crui::font_object<"icon.small"> = crui::draw<"icon.small">(type);
