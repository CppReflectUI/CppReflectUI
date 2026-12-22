// The map: nine tiles around the wearer as one collage under the round face, a dot where the wearer is, and
// whose map it is. Beside the clock stand bars for the satellites the watch hears. The platform fetches the tiles and writes their pixels. A finger moves the map, a double
// tap brings it nearer, the bezel changes the zoom both ways, two fingers size and turn it, one tap brings the
// map back to the wearer with north up,
// and a finger that stays still opens the navigation.

#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"
#include "../tiles.hpp"

#include <crui/crui.hpp>
#include <crui/animate.hpp>
#include <crui/gesture.hpp>
#include <crui/look.hpp>
#include <crui/painted.hpp>
#include <crui/pixels.hpp>
#include <crui/shown.hpp>
#include <crui/task.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <numbers>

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

// Where the wearer is, and how the collage of the map lies on the face: the point `anchor` of the map stands
// `at_x`, `at_y` from the middle, and the collage is sized and turned about it. While no finger is on the map
// the offset is nothing and the anchor is what the middle of the face shows.
constinit map_point told{};  // the place as the platform told it, at the platform's zoom
constinit map_point home{};  // the same place at the zoom shown
constinit map_point anchor{};
constinit bool placed = false;  // whether a place was told
constinit crui::state at_x{crui::length{0 * px}};
constinit crui::state at_y{crui::length{0 * px}};
constinit crui::state<crui::scale> size{crui::scale{}};
constinit crui::state<crui::decidegrees> heading{crui::decidegrees{0}};
// How many zooms nearer than the platform's the map is: a step of the bezel is a zoom, and a double tap
// one zoom nearer. From streets (15) that is from a whole town to single houses.
constexpr int nearest  = 2;
constexpr int farthest = -3;
constinit int nearer   = 0;
constexpr int furthest =
  8 * tile_pixels;  // from home each way: a walk of a few kilometres at the zoom of streets

// The collage is painted: each tile that the platform has written and the view wants, where it lies on the map.
// `drawn` counts the changes that no other state of the collage says, such as a tile that was written.
constinit crui::state drawn{crui::counter{}};
struct written {
  tile which;
  bool any;
};
constinit written held[tile_count]{};
struct collage_tile {
  std::int64_t x;  // its north west corner, in the map's pixels at the zoom shown
  std::int64_t y;
  bool shown;
};
constinit collage_tile collage[tile_count]{};

// Where a tile has not come the map shows squares of two of its own colours, as maps do: one small
// picture, repeated over the face, that moves with the map.
constexpr int check  = tok.size.map_check->raw();
constexpr int checks = 2 * check;  // the picture: two squares by two
constinit crui::pixel_room<checks, checks> ground_room;
constinit crui::pixels<checks, checks> ground{ground_room};

void draw_the_ground() {
  for (int y = 0; y < checks; ++y)
    for (int x = 0; x < checks; ++x)
      ground.put(
        x, y, (x / check + y / check) % 2 == 0 ? tok.color.map_ground : tok.color.map_check
      );
  ground.changed();
}

// The dot stays on the wearer's place while the map moves under the face.
constinit crui::state dot_x{crui::length{0 * px}};
constinit crui::state dot_y{crui::length{0 * px}};

// What the page knows of the place: none told yet, one that was kept, or where the wearer is now.
constinit bool fixed = false;
constinit crui::state place_is_told{false};
constinit crui::state live_is_hidden{true};
constinit crui::state kept_is_hidden{true};
constinit crui::state heard{crui::counter{}};

void mark_the_place() {
  place_is_told  = placed;
  live_is_hidden = !(placed && fixed);
  kept_is_hidden = !(placed && !fixed);
}

// Four bars, one more for each of these counts of satellites heard: a place takes four, and from there
// each three more.
constexpr int bar_counts[] = {1, 4, 7, 10};
constexpr int bar_wide     = tok.size.map_bar_wide->raw();
constexpr int bar_step     = bar_wide + tok.size.map_bar_gap->raw();
constexpr int bar_low      = tok.size.map_bar_low->raw();
constexpr int bar_rise     = tok.size.map_bar_rise->raw();
constexpr int bar_tallest  = bar_low + bar_rise * (static_cast<int>(std::size(bar_counts)) - 1);
constexpr int bars_wide =
  bar_step * static_cast<int>(std::size(bar_counts)) - tok.size.map_bar_gap->raw();

void paint_the_bars(crui::painted_line& line, crui::counter count) {
  for (int x = line.left(); x < line.right(); ++x) {
    const auto bar = static_cast<std::size_t>(x / bar_step);
    if (bar >= std::size(bar_counts) || x % bar_step >= bar_wide) continue;
    if (line.y() < bar_tallest - bar_low - static_cast<int>(bar) * bar_rise) continue;
    line.put(x, count.value >= bar_counts[bar] ? tok.color.map_ink : tok.color.map_ink_off);
  }
}

constexpr int own_size = crui::scale{}.count;  // of a collage drawn as large as it is

// The collage's turn and size as the numbers that take a place of the map to the face.
struct turned_by {
  double cos;
  double sin;
  double grown;  // pixels of the face for one of the map
};
turned_by turned_now() {
  const double angle = heading.get().tenths * std::numbers::pi / (180.0 * 10);
  return {
    .cos = std::cos(angle), .sin = std::sin(angle), .grown = size.get().count * 1.0 / own_size
  };
}

// The point of the map at the middle of the face.
map_point centre_now() {
  const turned_by by = turned_now();
  const double x = at_x.get().raw() / by.grown, y = at_y.get().raw() / by.grown;
  return {
    .zoom = home.zoom,
    .x    = anchor.x - std::llround(by.cos * x + by.sin * y),
    .y    = anchor.y - std::llround(by.cos * y - by.sin * x),
  };
}

// Where a point of the map lies, from the middle of the face.
crui::point on_the_face(map_point where) {
  const turned_by by = turned_now();
  const double x     = static_cast<double>(where.x - anchor.x) * by.grown;
  const double y     = static_cast<double>(where.y - anchor.y) * by.grown;
  return {
    static_cast<std::int32_t>(at_x.get().raw() + std::lround(by.cos * x - by.sin * y)),
    static_cast<std::int32_t>(at_y.get().raw() + std::lround(by.sin * x + by.cos * y)),
  };
}

void place() {
  const map_point centre = centre_now();
  const tile_view view   = tiles_at(centre, across);
  for (std::size_t slot = 0; slot < view.size(); ++slot)
    collage[slot] = {
      .x     = centre.x - across / 2 + view[slot].left,
      .y     = centre.y - across / 2 + view[slot].top,
      .shown = view[slot].exists && held[slot].any && held[slot].which == view[slot].which,
    };
  const crui::point dot = on_the_face(home);
  dot_x                 = crui::length{dot.x * px};
  dot_y                 = crui::length{dot.y * px};
  drawn                 = crui::counter{drawn.get().value + 1};
}

// The pixel of the repeated ground that lies at a point of the map.
int in_the_ground(std::int64_t at) { return static_cast<int>(((at % checks) + checks) % checks); }

void paint_the_sheet(
  crui::painted_line& line, crui::length x, crui::length y, crui::scale grown,
  crui::decidegrees turn, crui::counter /*what else was drawn*/
) {
  const crui::point at{across / 2 + x.raw(), across / 2 + y.raw()};
  // No ground where the tiles cover the face: all nine there and not drawn smaller, they reach beyond the
  // round face however it is turned.
  if (grown.count < own_size || !std::ranges::all_of(collage, &collage_tile::shown))
    crui::copy_turned(
      line,
      ground,
      {.at     = at,
       .pivot  = {in_the_ground(anchor.x), in_the_ground(anchor.y)},
       .scale  = grown,
       .turn   = turn,
       .repeat = true}
    );
  for (int slot = 0; slot < tile_count; ++slot)
    if (collage[slot].shown)
      crui::copy_turned(
        line,
        tiles[slot],
        {.at = at,
         .pivot =
           {static_cast<std::int32_t>(anchor.x - collage[slot].x),
            static_cast<std::int32_t>(anchor.y - collage[slot].y)},
         .scale = grown,
         .turn  = turn}
      );
}

// Makes what the middle of the face shows the anchor, no further from home than `furthest` each way.
void rest_on(map_point centre) {
  anchor = {
    .zoom = home.zoom,
    .x    = home.x + std::clamp<std::int64_t>(centre.x - home.x, -furthest, furthest),
    .y    = home.y + std::clamp<std::int64_t>(centre.y - home.y, -furthest, furthest),
  };
  at_x = crui::length{0 * px};
  at_y = crui::length{0 * px};
  place();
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
  if (!placed) return;
  const map_point before = centre_now();
  const map_point from   = home;
  const int steps        = std::clamp(nearer + asked, farthest, nearest) - nearer;
  nearer += steps;
  home =
    at_zoom(told, told.zoom + nearer);  // from what was told: a zoom further out forgets pixels
  rest_on({
    .zoom = home.zoom,
    .x    = home.x + at_steps(before.x - from.x, steps),
    .y    = home.y + at_steps(before.y - from.y, steps),
  });
  if (steps != 0) crui::spawn(say_the_zoom());
}

void zoom_in() { zoom_by(1); }
void turned(crui::counter steps) { zoom_by(steps.value); }

void back_to_the_place() {
  size    = crui::scale{};
  heading = crui::decidegrees{0};
  rest_on(home);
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

void moved(crui::length, crui::length, crui::scale, crui::decidegrees) { place(); }
constinit crui::effect view_follows{&moved, at_x, at_y, size, heading};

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
      .id            = "collage",
      .clickable     = false,
      .ignore_layout = true,
      .scrollable    = false,
      .size          = {across * px, across * px},
      .style         = crui::look<"map-grid">,
    },
    crui::painted(&paint_the_sheet, at_x, at_y, size, heading, drawn)
  ),
  crui::group({
    .clickable  = false,
    .hidden     = crui::bind(live_is_hidden),
    .scrollable = false,
    .x          = crui::bind(dot_x),
    .y          = crui::bind(dot_y),
    .style      = crui::look<"map-place">,
  }),
  crui::group({
    .clickable  = false,
    .hidden     = crui::bind(kept_is_hidden),
    .scrollable = false,
    .x          = crui::bind(dot_x),
    .y          = crui::bind(dot_y),
    .style      = crui::look<"map-place-kept">,
  }),
  crui::row(
    {
      .clickable  = false,
      .hidden     = crui::bind(zoom_is_said),
      .scrollable = false,
      .size       = {crui::size_content, crui::size_content},
      .style      = crui::look<"map-now">,
    },
    crui::label({.text = crui::bind(clock), .style = label_text}),
    crui::group(
      {
        .clickable  = false,
        .scrollable = false,
        .size       = {bars_wide * px, bar_tallest * px},
        .style      = crui::look<"map-grid">,
      },
      crui::painted(&paint_the_bars, heard)
    ),
    crui::label({.text = crui::bind(heard, "{}"), .style = label_text})
  ),
  crui::label({
    .hidden = crui::bind(zoom_unsaid),
    .text   = crui::bind(zoom_said),
    .style  = crui::look<"map-zoom"> | label_text,
  }),
  crui::column(
    {
      .clickable  = false,
      .hidden     = crui::bind(place_is_told),
      .scrollable = false,
      .size       = {crui::size_content, crui::size_content},
      .style      = crui::look<"map-none">,
    },
    crui::label({.text = "NO PLACE YET", .style = crui::look<"map-note"> | label_text}),
    crui::label(
      {.text = "Looking for satellites", .style = crui::look<"map-note-muted"> | caption_text}
    )
  ),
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

// The size of the collage at so many zooms nearer than the one shown.
constexpr crui::scale sized(int zooms) {
  return {zooms >= 0 ? own_size << zooms : own_size >> -zooms};
}
// How many zooms nearer a size of the collage is, to the nearest.
int zooms_of(crui::scale grown) {
  return static_cast<int>(std::lround(std::log2(grown.count * 1.0 / own_size)));
}

// A finger moves the map freely, and two fingers size and turn it, each pinch by at most `one_pinch` zooms:
// the nine tiles cover no more. When they lift, the collage glides to the nearest zoom, whose tiles then come.
// The task belongs to the page.
constexpr int one_pinch = 2;
crui::task<> follow_the_fingers(crui::obj page) {
  for (;;) {
    co_await crui::dragged(
      page,
      {
        .scale = crui::with_pinch(
          size,
          sized(std::max(farthest - nearer, -one_pinch)),
          sized(std::min(nearest - nearer, one_pinch))
        ),
        .turn = crui::with_twist(heading),
        .x    = crui::with_finger(at_x, -furthest * px, furthest * px),
        .y    = crui::with_finger(at_y, -furthest * px, furthest * px),
      }
    );
    rest_on(centre_now());
    const int zooms = zooms_of(size.get());
    if (size.get() != sized(zooms))
      co_await crui::animate(size, sized(zooms), *tok.duration.map_glide);
    zoom_by(zooms);
    size = crui::scale{};
  }
}

void start(crui::held<map> page) {
  draw_the_ground();
  view_follows.start();
  place();  // hides the tiles that hold nothing yet, a place or none
  const auto face = page->get<"map">();
  crui::spawn(follow_the_fingers(face), face);
  crui::spawn(follow_a_hold(face), face);
}

}  // namespace

constinit const crui::page map_page = crui::page_of<map, {.on_shown = &start}>;

map_picture& map_tile(int slot) { return tiles[static_cast<std::size_t>(slot)]; }

void set_map_home(map_point where) {
  const map_point from = home;
  told                 = where;
  home                 = at_zoom(told, told.zoom + nearer);
  anchor               = {
                  .zoom = home.zoom,
                  .x    = home.x + (anchor.x - from.x),
                  .y    = home.y + (anchor.y - from.y),
  };
  placed = true;
  mark_the_place();
  place();
}

void set_map_signal(signal_told said) {
  heard = crui::counter{said.heard};
  fixed = said.fix;
  mark_the_place();
}

map_point map_centre() { return centre_now(); }

void map_holds(int slot, tile which) {
  held[static_cast<std::size_t>(slot)] = {.which = which, .any = true};
  place();
}

}  // namespace watch
