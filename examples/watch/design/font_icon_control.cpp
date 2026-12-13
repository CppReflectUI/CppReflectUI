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
      "airplane", "alarm", "barbell", "bell-slash", "bicycle", "book-open", "calculator",
      "calendar", "camera", "car", "chat-circle", "clock", "cloud-sun", "coins", "credit-card",
      "door", "drop", "envelope", "flag-checkered", "flashlight", "gear", "heartbeat", "house",
      "key", "lamp", "magnifying-glass", "map-trifold", "microphone", "minus", "moon", "mountains",
      "music-notes", "newspaper", "note-pencil", "pause", "person-simple-run", "phone", "play",
      "plus", "radio", "signpost", "speaker-high", "timer", "waves", "wifi-high", "wind">}}
);

}  // namespace

template <>
const crui::drawn_font crui::font_object<"icon.control"> = crui::draw<"icon.control">(type);
