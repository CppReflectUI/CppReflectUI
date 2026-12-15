// The only file that draws the font of icon.app-s: the other files name it with
// crui::font_of<"icon.app-s"> and draw nothing.

#include "design.hpp"

#include <crui/font.hpp>
#include <crui/icons.hpp>
#include <crui/icons_font.hpp>
#include <crui/look.hpp>

namespace {

// The applications of the launcher.
constexpr auto type = crui::typeface(
  {{"Phosphor",
    700,
    crui::icons::phosphor_bold_ttf,
    crui::glyphs<
      "airplane", "alarm", "barbell", "bicycle", "book-open", "calculator", "calendar", "camera",
      "car", "clock", "cloud-sun", "credit-card", "door", "drop", "envelope", "flashlight", "gear",
      "heartbeat", "house", "key", "lamp", "magnifying-glass", "map-trifold", "microphone", "moon",
      "mountains", "music-notes", "newspaper", "note-pencil", "person-simple-run", "phone", "radio",
      "timer", "waves", "wind">}}
);

}  // namespace

template <>
const crui::drawn_font crui::font_object<"icon.app-s"> = crui::draw<"icon.app-s">(type);
