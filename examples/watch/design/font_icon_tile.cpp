// The only file that draws the sizes of the launcher's icons: the other files name them as watch::tile_icons and
// draw nothing.

#include "design.hpp"
#include "fonts.hpp"
#include "tile_glyphs.hpp"

#include <crui/font.hpp>
#include <crui/icons_font.hpp>

namespace watch {

using namespace crui::units;

constinit const crui::sized_font tile_icons = crui::font<crui::icons::phosphor_bold_ttf>.sizes(
  smallest_icon * px, largest_icon * px, tile_glyphs
);

}  // namespace watch
