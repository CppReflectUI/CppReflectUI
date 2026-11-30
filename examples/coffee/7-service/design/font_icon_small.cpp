// The only file that draws the font of icon.small: the other files name it with
// lv::font_of<"icon.small"> and draw nothing.

#include "design.hpp"

#include <lv/font.hpp>
#include <lv/icons.hpp>
#include <lv/icons_font.hpp>
#include <lv/look.hpp>

namespace {

constexpr auto type = lv::typeface(
  {{"Phosphor",
    700,
    lv::icons::phosphor_bold_ttf,
    lv::glyphs<"caret-left", "caret-right", "check", "minus", "plus">}}
);

}  // namespace

template <>
const lv::drawn_font lv::font_object<"icon.small"> = lv::draw<"icon.small">(type);
