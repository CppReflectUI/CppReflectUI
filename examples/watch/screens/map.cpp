// The map: nine tiles around the wearer as one sheet under the round face, a dot where the wearer is, and
// whose map it is. The platform fetches the tiles and writes their pixels; a tap opens the navigation.

#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"
#include "../tiles.hpp"

#include <crui/crui.hpp>
#include <crui/look.hpp>
#include <crui/pixels.hpp>
#include <crui/shown.hpp>

#include <cstddef>

namespace watch {
namespace {

using namespace crui::units;

//! [map]
constexpr int tile_count = tiles_a_side * tiles_a_side;
constexpr int sheet      = tiles_a_side * tile_pixels;

// The pixels of the tiles are nothing but zeros until a tile is written, so a device keeps them where
// its zeroed data lies.
constinit crui::pixel_room<tile_pixels, tile_pixels> rooms[tile_count];
constinit map_picture tiles[tile_count]{
  map_picture{rooms[0]},
  map_picture{rooms[1]},
  map_picture{rooms[2]},
  map_picture{rooms[3]},
  map_picture{rooms[4]},
  map_picture{rooms[5]},
  map_picture{rooms[6]},
  map_picture{rooms[7]},
  map_picture{rooms[8]},
};

// Where the sheet's corner lies on the face.
constinit crui::state sheet_left{crui::length{0 * px}};
constinit crui::state sheet_top{crui::length{0 * px}};

template <int Slot>
constexpr auto tile_at = crui::image({
  .src = crui::bind(tiles[Slot]),
  .x   = (Slot % tiles_a_side) * tile_pixels * px,
  .y   = (Slot / tiles_a_side) * tile_pixels * px,
});

constexpr auto map = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"page">,
    .on_clicked = [] { show(screen::navigation); },
    .on_swiped  = &not_a_tap,
  },
  crui::group(
    {
      .clickable     = false,
      .ignore_layout = true,
      .scrollable    = false,
      .size          = {sheet * px, sheet * px},
      .x             = crui::bind(sheet_left),
      .y             = crui::bind(sheet_top),
      .style         = crui::look<"map-grid">,
    },
    tile_at<0>, tile_at<1>, tile_at<2>, tile_at<3>, tile_at<4>, tile_at<5>, tile_at<6>, tile_at<7>,
    tile_at<8>
  ),
  crui::group({.clickable = false, .scrollable = false, .style = crui::look<"map-place">}), now,
  crui::label(
    {.text = "© OpenStreetMap contributors", .style = crui::look<"map-credit"> | caption_text}
  )
);
//! [map]

}  // namespace

constinit const crui::page map_page = crui::page_of<map>;

map_picture& map_tile(int slot) { return tiles[static_cast<std::size_t>(slot)]; }

void set_map(int left, int top) {
  sheet_left = crui::length{left * px};
  sheet_top  = crui::length{top * px};
}

}  // namespace watch
