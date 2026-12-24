// The only file that draws the font of icon.turn: the other files name it with
// crui::font_of<"icon.turn"> and draw nothing.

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
    crui::glyphs<
      "arrow-bend-up-left", "arrow-bend-up-right", "arrow-down-left", "arrow-down-right",
      "arrow-u-down-left", "arrow-up", "arrow-up-left", "arrow-up-right", "arrows-clockwise",
      "crosshair", "flag-checkered", "hourglass", "pause", "prohibit", "signpost", "wifi-slash">}}
);

}  // namespace

template <>
const crui::drawn_font crui::font_object<"icon.turn"> = crui::draw<"icon.turn">(type);
