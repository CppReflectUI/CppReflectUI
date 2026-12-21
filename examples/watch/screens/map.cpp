// The map: nine tiles around the wearer as one sheet under the round face, a dot where the wearer is, and
// whose map it is. The platform fetches the tiles and writes their pixels. A finger moves the map, a double
// tap brings it nearer, the bezel changes the zoom both ways, one tap brings the map back to the wearer,
// and a finger that stays still opens the navigation.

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
#include <crui/task.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>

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
constinit map_point told{};  // the place as the platform told it, at the platform's zoom
constinit map_point home{};  // the same place at the zoom shown
constinit crui::state pan_x{crui::length{0 * px}};
constinit crui::state pan_y{crui::length{0 * px}};
// How many zooms nearer than the platform's the map is: a step of the bezel is a zoom, and a double tap
// one zoom nearer. From streets (15) that is from a whole town to single houses.
constexpr int nearest  = 2;
constexpr int farthest = -3;
constinit int nearer   = 0;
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

// Where a tile has not come the map shows squares of two of its own colours, as maps do: one small
// picture, repeated over the face, that moves with the map.
constexpr int check  = tok.size.map_check->raw();
constexpr int checks = 2 * check;  // the picture: two squares by two
constinit crui::pixel_room<checks, checks> ground_room;
constinit crui::pixels<checks, checks> ground{ground_room};
constinit crui::state ground_x{crui::length{0 * px}};
constinit crui::state ground_y{crui::length{0 * px}};

void draw_the_ground() {
  for (int y = 0; y < checks; ++y)
    for (int x = 0; x < checks; ++x)
      ground.put(
        x, y, (x / check + y / check) % 2 == 0 ? tok.color.map_ground : tok.color.map_check
      );
  ground.changed();
}

// How far the repeated picture is shifted so that its squares stay on the map's ground.
constexpr crui::length shift_of(std::int64_t at) {
  return crui::length{static_cast<int>(-(((at % checks) + checks) % checks)) * px};
}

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
  const map_point centre = centre_now();
  ground_x               = shift_of(centre.x - across / 2);
  ground_y               = shift_of(centre.y - across / 2);
  dot_x                  = crui::length{-pan_x.get().raw() * px};
  dot_y                  = crui::length{-pan_y.get().raw() * px};
}

crui::length within(std::int64_t pan) {
  return crui::length{static_cast<int>(std::clamp<std::int64_t>(pan, -furthest, furthest)) * px};
}

// The middle of the face stays on its ground while the zoom changes.
// The zoom is said for a moment after it changed. The task belongs to the whole program: it only sets
// states.
char zoom_reading[sizeof "ZOOM 00"];
constinit crui::state<const char*> zoom_said{""};

// The credit is written along the bottom of the face, 22 degrees to each side of the lowest point: the
// width of its words at that radius and a letter of air at each end. An angle counts from the right, with
// the clock.
constexpr int lowest       = 90;
constexpr int credit_half  = 22;
constexpr auto credit_from = (lowest - credit_half) * crui::deg;
constexpr auto credit_to   = (lowest + credit_half) * crui::deg;
constexpr auto credit_size = (2 * credit_half) * crui::deg;
constinit crui::state zoom_unsaid{true};
constinit crui::state zoom_is_said{false};
constinit int zooms_said = 0;

crui::task<> say_the_zoom() {
  const int mine = ++zooms_said;
  std::snprintf(zoom_reading, sizeof zoom_reading, "ZOOM %d", home.zoom);
  zoom_said   = zoom_reading;
  zoom_unsaid = false, zoom_is_said = true;
  co_await crui::sleep(*tok.duration.map_zoom);
  if (mine == zooms_said) zoom_unsaid = true, zoom_is_said = false;
}

void zoom_by(int asked) {
  const int steps = std::clamp(nearer + asked, farthest, nearest) - nearer;
  nearer += steps;
  home =
    at_zoom(told, told.zoom + nearer);  // from what was told: a zoom further out forgets pixels
  const crui::length x = within(at_steps(pan_x.get().raw(), steps));
  const crui::length y = within(at_steps(pan_y.get().raw(), steps));
  pan_x                = x;
  pan_y                = y;
  place();
  if (steps != 0) crui::spawn(say_the_zoom());
}

void zoom_in() { zoom_by(1); }
void turned(crui::counter steps) { zoom_by(steps.value); }

void back_to_the_place() {
  pan_x = crui::length{0 * px};
  pan_y = crui::length{0 * px};
}

// One tap brings the map back to the place, once no second tap has made it a double tap. A double tap and
// a long press are no tap. The task belongs to the whole program: it only sets states.
constinit int taps = 0;
crui::task<> tapped_once() {
  const int mine = ++taps;
  co_await crui::sleep(*tok.duration.map_tap);
  if (mine == taps) back_to_the_place();
}
void tapped() { crui::spawn(tapped_once()); }
void tapped_twice() {
  ++taps;
  zoom_in();
}

// A finger that stays still on the map opens the navigation; one that moves the map is no such finger. The
// task belongs to the page.
crui::task<> follow_a_hold(crui::obj page) {
  while (!co_await crui::hold(page, *tok.duration.map_hold)) {
  }
  ++taps;
  show(screen::navigation);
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
    .id                = "map",
    .scroll_dir        = "none",
    .style             = crui::look<"page">,
    .on_double_clicked = &tapped_twice,
    .on_single_clicked = &tapped,
    .on_swiped         = &not_a_tap,
    .on_turned         = &turned,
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
    crui::image({
      .inner_align = "tile",
      .offset_x    = crui::bind(ground_x),
      .offset_y    = crui::bind(ground_y),
      .size        = {across * px, across * px},
      .src         = crui::bind(ground),
    }),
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
  crui::label({
    .hidden = crui::bind(zoom_is_said),
    .text   = crui::bind(clock),
    .style  = crui::look<"map-now"> | label_text,
  }),
  crui::label({
    .hidden = crui::bind(zoom_unsaid),
    .text   = crui::bind(zoom_said),
    .style  = crui::look<"map-zoom"> | label_text,
  }),
  crui::arc({
    .bg_angles = {credit_from, credit_to},
    .clickable = false,
    .style     = crui::look<"map-rim"> | crui::style({.arc_rounded = false}),
  }),
  crui::widget<"arclabel">({
    .angle_size            = credit_size,
    .angle_start           = credit_from,
    .dir                   = "counter_clockwise",
    .radius                = tok.size.map_credit_radius->raw(),
    .text                  = "© OpenStreetMap",
    .text_horizontal_align = "center",
    .style                 = crui::look<"map-credit"> | caption_text,
  })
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
  draw_the_ground();
  view_follows.start();
  const auto face = page->get<"map">();
  crui::spawn(follow_the_finger(face), face);
  crui::spawn(follow_a_hold(face), face);
}

}  // namespace

constinit const crui::page map_page = crui::page_of<map, {.on_shown = &start}>;

map_picture& map_tile(int slot) { return tiles[static_cast<std::size_t>(slot)]; }

void set_map_home(map_point where) {
  told = where;
  home = at_zoom(told, told.zoom + nearer);
  place();
}

map_point map_centre() { return centre_now(); }

void map_holds(int slot, tile which) {
  held[static_cast<std::size_t>(slot)] = {.which = which, .any = true};
  place();
}

}  // namespace watch
