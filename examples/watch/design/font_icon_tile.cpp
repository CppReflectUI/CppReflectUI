// The only file that draws the sizes of the launcher's icons: the other files name them as watch::tile_icons and
// draw nothing.

#include "design.hpp"
#include "fonts.hpp"

#include <crui/font.hpp>
#include <crui/icons.hpp>
#include <crui/icons_font.hpp>

namespace watch {

using namespace crui::units;

// The font draws only the applications' icons.
constinit const crui::sized_font tile_icons = crui::font<crui::icons::phosphor_bold_ttf>.sizes(
  smallest_icon * px, largest_icon * px,
  crui::glyphs<
    "alarm", "calculator", "calendar", "cloud-sun", "dice-five", "drop", "envelope", "flashlight",
    "hourglass", "info", "map-trifold", "music-notes", "timer", "wind">
);

}  // namespace watch
