// The map: nine tiles around the wearer as one sheet under the round face, a dot where the wearer is, and
// whose map it is. The platform fetches the tiles and writes their pixels; a tap opens the navigation.

#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"
#include "../tiles.hpp"

#include <crui/crui.hpp>
#include <crui/gesture.hpp>
#include <crui/look.hpp>
#include <crui/pixels.hpp>
#include <crui/shown.hpp>

#include <cstddef>

namespace watch {
namespace {

using namespace crui::units;

//! [map]
constexpr int tile_count = tiles_a_side * tiles_a_side;
constexpr int across     = tok.size.face->raw();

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

// Where the wearer is, and how far from there the middle of the face lies: a finger moves the map, so the
// centre goes the other way.
constinit map_point home{};
constinit crui::state pan_x{crui::length{0 * px}};
constinit crui::state pan_y{crui::length{0 * px}};
constexpr int furthest =
  8 * tile_pixels;  // from home each way: a walk of a few kilometres at the zoom of streets

// Each picture shows one tile and lies where that tile is in the view; it is hidden until the platform
// has written the tile that belongs there.
constinit crui::state<crui::length> lefts[tile_count];
constinit crui::state<crui::length> tops[tile_count];
constinit crui::state<bool> empties[tile_count];
struct written {
  tile which;
  bool any;
};
constinit written held[tile_count]{};

// The dot stays on the wearer's place while the map moves under the face.
constinit crui::state dot_x{crui::length{0 * px}};
constinit crui::state dot_y{crui::length{0 * px}};

map_point centre_now() {
  return {.zoom = home.zoom, .x = home.x + pan_x.get().raw(), .y = home.y + pan_y.get().raw()};
}

void place() {
  const tile_view view = tiles_at(centre_now(), across);
  for (std::size_t slot = 0; slot < view.size(); ++slot) {
    lefts[slot]   = crui::length{view[slot].left * px};
    tops[slot]    = crui::length{view[slot].top * px};
    empties[slot] = !(view[slot].exists && held[slot].any && held[slot].which == view[slot].which);
  }
  dot_x = crui::length{-pan_x.get().raw() * px};
  dot_y = crui::length{-pan_y.get().raw() * px};
}

void moved(crui::length, crui::length) { place(); }
constinit crui::effect view_follows{&moved, pan_x, pan_y};

template <int Slot>
constexpr auto tile_at = crui::image({
  .hidden = crui::bind(empties[Slot]),
  .src    = crui::bind(tiles[Slot]),
  .x      = crui::bind(lefts[Slot]),
  .y      = crui::bind(tops[Slot]),
});

constexpr auto map = crui::group(
  {
    .id         = "map",
    .scroll_dir = "none",
    .style      = crui::look<"page">,
    .on_clicked = [] { show(screen::navigation); },
    .on_swiped  = &not_a_tap,
  },
  crui::group(
    {
      .id            = "sheet",
      .clickable     = false,
      .ignore_layout = true,
      .scrollable    = false,
      .size          = {across * px, across * px},
      .style         = crui::look<"map-grid">,
    },
    tile_at<0>, tile_at<1>, tile_at<2>, tile_at<3>, tile_at<4>, tile_at<5>, tile_at<6>, tile_at<7>,
    tile_at<8>
  ),
  crui::group({
    .clickable  = false,
    .scrollable = false,
    .x          = crui::bind(dot_x),
    .y          = crui::bind(dot_y),
    .style      = crui::look<"map-place">,
  }),
  now,
  crui::label(
    {.text = "© OpenStreetMap contributors", .style = crui::look<"map-credit"> | caption_text}
  )
);
//! [map]

// A finger moves the map freely, as far as `furthest` from home. The task belongs to the page.
crui::task<> follow_the_finger(crui::obj page) {
  for (;;)
    co_await crui::dragged(
      page,
      {
        .x = crui::against_finger(pan_x, -furthest * px, furthest * px),
        .y = crui::against_finger(pan_y, -furthest * px, furthest * px),
      }
    );
}

void start(crui::held<map> page) {
  view_follows.start();
  const auto face = page->get<"map">();
  crui::spawn(follow_the_finger(face), face);
}

}  // namespace

constinit const crui::page map_page = crui::page_of<map, {.on_shown = &start}>;

map_picture& map_tile(int slot) { return tiles[static_cast<std::size_t>(slot)]; }

void set_map_home(map_point where) {
  home = where;
  place();
}

map_point map_centre() { return centre_now(); }

void map_holds(int slot, tile which) {
  held[static_cast<std::size_t>(slot)] = {.which = which, .any = true};
  place();
}

}  // namespace watch
