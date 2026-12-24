// The only file that draws the font of icon.control: the other files name it with
// crui::font_of<"icon.control"> and draw nothing.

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
      "alarm", "arrow-counter-clockwise", "bell", "bicycle", "bluetooth", "chat-circle", "cloud",
      "cloud-fog", "cloud-lightning", "cloud-rain", "cloud-snow", "cloud-sun", "crosshair",
      "flag-checkered", "flashlight", "hourglass", "map-trifold", "minus", "music-notes",
      "navigation-arrow", "pause", "person-simple-walk", "play", "plus", "signpost", "speaker-high",
      "speaker-slash", "stop", "sun", "timer", "wifi-high", "wifi-low", "wifi-medium",
      "wifi-none">}}
);

}  // namespace

template <>
const crui::drawn_font crui::font_object<"icon.control"> = crui::draw<"icon.control">(type);
