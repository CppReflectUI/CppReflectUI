// The map: nine tiles around the wearer as one collage under the round face, a dot where the wearer is, and
// whose map it is. Beside the clock stand bars for the satellites the watch hears. The platform fetches the
// tiles and writes their pixels. A finger moves the map, two fingers size and turn it, a double tap brings it
// nearer, the bezel changes the zoom both ways, and a finger that stays still opens a menu: the place, north
// up, the route, the size of the street names and dark. While a tile of the view has not come the map says
// NO TILES YET under the time of day.
//
// DARK turns the lightness of every colour of the map round (crui::lightness_inverted): the tiles where they
// are decoded, the ground, the route and the bars where they are drawn, and the plates, the keys and the
// credit by the `alt` state, whose layers of the looks hold the dark colours.

#include "menu.hpp"
#include "now.hpp"
#include "pages.hpp"
#include "route_keys.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"
#include "../tiles.hpp"

#include <crui/crui.hpp>
#include <crui/animate.hpp>
#include <crui/gesture.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/painted.hpp>
#include <crui/collage.hpp>
#include <crui/pixels.hpp>
#include <crui/shown.hpp>
#include <crui/task.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <numbers>
#include <ranges>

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
constexpr int own_size = crui::scale{}.count;  // of a collage drawn as large as it is
// The collage as it is drawn: its size and the magnification of the names together.
constinit crui::state<crui::scale> drawn_size{crui::scale{}};
// How many zooms nearer than the platform's the map is: a step of the bezel is a zoom, and a double tap
// one zoom nearer. From streets (15) that is from a whole town to single houses.
constexpr int nearest  = 2;
constexpr int farthest = -3;
constinit int nearer   = 0;

//! [names]
constinit map_names names = map_names::as_drawn;
constinit crui::state names_as_drawn{true};
constinit crui::state names_half_again{false};
constinit crui::state names_twice{false};

// Larger names come from tiles one zoom further out, magnified.
int coarser() { return names == map_names::as_drawn ? 0 : 1; }
constexpr int magnified(map_names chosen) {
  switch (chosen) {
    case map_names::half_again:
      return own_size * 3 / 2;
    case map_names::twice:
      return own_size * 2;
    default:
      return own_size;
  }
}
//! [names]
crui::scale as_drawn_on_the_face() { return {size.get().count * magnified(names) / own_size}; }
constexpr int furthest =
  8 * tile_pixels;  // from home each way: a walk of a few kilometres at the zoom of streets

struct written {
  tile which;
  bool any;
  bool dark;  // the mode the pixels were written in: a tile of the other one is not shown
};
constinit written held[tile_count]{};
// Where a tile has not come the map shows squares of two of its own colours, as maps do: one small
// picture, repeated over the face, that moves with the map.
constexpr int check  = tok.size.map_check->raw();
constexpr int checks = 2 * check;  // the picture: two squares by two
constinit crui::pixel_room<checks, checks> ground_room;
constinit crui::pixels<checks, checks> ground{ground_room};

// A dark colour of the tokens is the rule's own: the plates then lie on the dark map as the light ones on
// the light.
constexpr bool is_dark_form(const auto& dark, const auto& light) {
  const auto ruled = crui::lightness_inverted(*light);
  return (*dark).red == ruled.red && (*dark).green == ruled.green && (*dark).blue == ruled.blue;
}
static_assert(is_dark_form(tok.color.map_ground_dark, tok.color.map_ground));
static_assert(is_dark_form(tok.color.map_ink_dark, tok.color.map_ink));
static_assert(is_dark_form(tok.color.map_ink_muted_dark, tok.color.map_ink_muted));

// A colour of a token as the map draws it now.
auto in_map_colours(const auto& colour) { return map_colours()(*colour); }

// The collage of the map: the ground under all, then each tile that the platform has written and the view
// wants, where it lies from the anchor.
constinit crui::collage_pictures<1 + tile_count> pictures;

//! [way]
// The route on the map. Its points are told once, at one zoom, from its first point; a move of the map or
// another zoom only lays the line anew.
constexpr int way_zoom = 17;
constinit crui::collage_line<most_route_points> way;
constinit map_point way_starts{};
constinit bool way_is_muted = false;  // while the route is paused

// The line's colours, as the map's are now.
void colour_the_way() {
  way.draw_as({
    .color      = in_map_colours(way_is_muted ? tok.color.map_ink_muted : tok.color.map_way),
    .width      = tok.size.map_way,
    .edge_color = in_map_colours(tok.color.map_ground),
    .edge_width = tok.size.map_way_edge,
  });
}

void lay_the_way() {
  const map_point start = at_zoom(way_starts, home.zoom);
  const int nearer_by   = home.zoom - way_zoom;
  way.place(
    {static_cast<std::int32_t>(start.x - anchor.x), static_cast<std::int32_t>(start.y - anchor.y)},
    {nearer_by >= 0 ? own_size << nearer_by : own_size >> -nearer_by}
  );
}
//! [way]

void draw_the_ground() {
  const auto plain   = in_map_colours(tok.color.map_ground);
  const auto checked = in_map_colours(tok.color.map_check);
  for (int y = 0; y < checks; ++y)
    for (int x = 0; x < checks; ++x)
      ground.put(x, y, (x / check + y / check) % 2 == 0 ? plain : checked);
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
constinit crui::state aim_is_hidden{true};
// Whether no tile of the view is missing: where one is, the ground shows in its place.
constinit crui::state tiles_are_there{true};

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

// It follows kept.map_dark too, so that the bars are drawn again in the other colours.
void paint_the_bars(crui::painted_line& line, crui::counter count, bool) {
  const auto lit = in_map_colours(tok.color.map_ink), unlit = in_map_colours(tok.color.map_ink_off);
  for (int x = line.left(); x < line.right(); ++x) {
    const auto bar = static_cast<std::size_t>(x / bar_step);
    if (bar >= std::size(bar_counts) || x % bar_step >= bar_wide) continue;
    if (line.y() < bar_tallest - bar_low - static_cast<int>(bar) * bar_rise) continue;
    line.put(x, count.value >= bar_counts[bar] ? lit : unlit);
  }
}

// The collage's turn and size as the numbers that take a place of the map to the face.
struct turned_by {
  double cos;
  double sin;
  double grown;  // pixels of the face for one of the map
};
turned_by turned_now() {
  const double angle = heading.get().tenths * std::numbers::pi / (180.0 * 10);
  return {
    .cos   = std::cos(angle),
    .sin   = std::sin(angle),
    .grown = as_drawn_on_the_face().count * 1.0 / own_size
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

// The pixel of the repeated ground that lies at a point of the map.
int in_the_ground(std::int64_t at) { return static_cast<int>(((at % checks) + checks) % checks); }

// Puts the tile of `slot` on the collage, if it has come. True when it did.
bool lay(std::size_t slot, const placed_tile& wanted, map_point centre) {
  const bool there =
    held[slot].any && held[slot].which == wanted.which && held[slot].dark == kept.map_dark.get();
  if (!wanted.exists || !there) {
    pictures.hide(1 + slot);
    return false;
  }
  pictures.put(
    1 + slot,
    tiles[slot],
    {static_cast<std::int32_t>(centre.x - across / 2 + wanted.left - anchor.x),
     static_cast<std::int32_t>(centre.y - across / 2 + wanted.top - anchor.y)}
  );
  return true;
}

void place() {
  drawn_size = as_drawn_on_the_face();
  lay_the_way();
  const map_point centre = centre_now();
  const tile_view view   = tiles_at(centre, across);
  int laid               = 0;
  bool missing           = false;
  for (std::size_t slot = 0; slot < view.size(); ++slot) {
    const bool there = lay(slot, view[slot], centre);
    laid += there ? 1 : 0;
    missing |= view[slot].exists && !there;  // beyond the world's edge no tile ever comes
  }
  tiles_are_there = !placed || !missing;  // with no place told the page says that instead
  // No ground where the tiles cover the face: all there and not drawn smaller, they reach beyond the round
  // face however it is turned.
  if (drawn_size.get().count < own_size || laid < tile_count)
    pictures.put_repeated(0, ground, {-in_the_ground(anchor.x), -in_the_ground(anchor.y)});
  else
    pictures.hide(0);
  const crui::point dot = on_the_face(home);
  dot_x                 = crui::length{dot.x * px};
  dot_y                 = crui::length{dot.y * px};
  // A mark says what the middle is once the map was moved off the wearer's place.
  constexpr int near_home = tok.size.target->raw() / 2;
  aim_is_hidden           = !placed || std::hypot(dot.x, dot.y) < near_home;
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
  std::snprintf(zoom_reading, sizeof zoom_reading, "ZOOM %d", home.zoom + coarser());
  zoom_said   = zoom_reading;
  zoom_unsaid = false, zoom_is_said = true;
  co_await crui::sleep(*tok.duration.map_zoom);
  if (mine == zooms_said) zoom_unsaid = true, zoom_is_said = false;
}

// Shows the same ground from tiles `steps` zooms nearer than the collage's, after the zoom or the names changed.
void show_from(int steps, map_point before, map_point from) {
  home = at_zoom(
    told, told.zoom + nearer - coarser()
  );  // from what was told: a zoom further out forgets pixels
  rest_on({
    .zoom = home.zoom,
    .x    = home.x + at_steps(before.x - from.x, steps),
    .y    = home.y + at_steps(before.y - from.y, steps),
  });
  place();
}

void zoom_by(int asked) {
  if (!placed) return;
  const map_point before = centre_now();
  const map_point from   = home;
  const int steps        = std::clamp(nearer + asked, farthest, nearest) - nearer;
  nearer += steps;
  show_from(steps, before, from);
  if (steps != 0) crui::spawn(say_the_zoom());
}

void zoom_in() { zoom_by(1); }
void turned(crui::counter steps) { zoom_by(steps.value); }

constinit crui::state menu_is_hidden{true};
using menu_of_the_map = held_menu<menu_is_hidden>;
void close_the_menu() { menu_of_the_map::close(); }

void tapped_twice() { zoom_in(); }

void show_my_place() {
  close_the_menu();
  size = crui::scale{};
  rest_on(home);
}
void turn_dark_or_light() {
  close_the_menu();
  kept.map_dark = !kept.map_dark.get();
}
void turn_north_up() {
  close_the_menu();
  heading = crui::decidegrees{0};
}
// The middle of the map is where the wearer goes; while a route is held the key shows it.
void show_the_route() {
  close_the_menu();
  if (!guided.get()) go_to(place_of(centre_now()));
  nav.replace(screen::navigation);
}
template <map_names Chosen>
void choose_names() {
  close_the_menu();
  set_map_names(Chosen);
}

constinit crui::computed route_word{
  [](bool on_a_route) { return on_a_route ? "ROUTE" : "GO HERE"; }, guided
};

//! [menu]
constexpr auto menu_key(crui::tree_node auto art, const char* name, crui::tree_handler auto then) {
  return crui::button(
    {.alt = crui::bind(kept.map_dark), .style = crui::look<"map-key">, .on_clicked = then},
    art,
    crui::label({.text = name, .style = label_text})
  );
}
template <auto& On>
constexpr auto names_key(crui::tree_node auto art, const char* name, crui::tree_handler auto then) {
  return crui::button(
    {.alt        = crui::bind(kept.map_dark),
     .checked    = crui::bind(On),
     .style      = crui::look<"map-key">,
     .on_clicked = then},
    art,
    crui::label({.text = name, .style = label_text})
  );
}

constexpr auto menu = crui::column(
  {
    .hidden     = crui::bind(menu_is_hidden),
    .scrollable = false,
    .style      = crui::look<"map-menu">,
    .on_clicked = &close_the_menu,
  },
  crui::row(
    {.clickable  = false,
     .hidden     = crui::bind(no_route),
     .scrollable = false,
     .size       = {crui::size_content, crui::size_content},
     .style      = crui::look<"map-keys">},
    pause_key<&close_the_menu>(crui::look<"map-key">),
    stop_key<&close_the_menu>(crui::look<"map-key">)
  ),
  crui::row(
    {.clickable  = false,
     .scrollable = false,
     .size       = {crui::size_content, crui::size_content},
     .style      = crui::look<"map-keys">},
    menu_key(crui::icon<"crosshair">({.style = control_icons}), "HERE", &show_my_place),
    menu_key(crui::icon<"navigation-arrow">({.style = control_icons}), "NORTH", &turn_north_up),
    crui::button(
      {.alt        = crui::bind(kept.map_dark),
       .style      = crui::look<"map-key">,
       .on_clicked = &show_the_route},
      crui::icon<"signpost">({.style = control_icons}),
      crui::label({.text = crui::bind(route_word), .style = label_text})
    )
  ),
  crui::row(
    {.clickable  = false,
     .scrollable = false,
     .size       = {crui::size_content, crui::size_content},
     .style      = crui::look<"map-keys">},
    names_key<names_as_drawn>(
      crui::label({.text = "Aa", .style = caption_text}), "1X", &choose_names<map_names::as_drawn>
    ),
    names_key<names_half_again>(
      crui::label({.text = "Aa", .style = label_text}), "1.5X", &choose_names<map_names::half_again>
    ),
    names_key<names_twice>(
      crui::label({.text = "Aa", .style = title_text}), "2X", &choose_names<map_names::twice>
    )
  ),
  crui::row(
    {.clickable  = false,
     .scrollable = false,
     .size       = {crui::size_content, crui::size_content},
     .style      = crui::look<"map-keys">},
    names_key<kept.map_dark>(
      crui::icon<"moon">({.style = control_icons}), "DARK", &turn_dark_or_light
    )
  )
);
//! [menu]

void moved(crui::length, crui::length, crui::scale, crui::decidegrees) { place(); }
constinit crui::effect view_follows{&moved, at_x, at_y, size, heading};

// What the page draws itself follows DARK; the tiles of the other mode hide until the platform writes them.
void colour_the_map(bool) {
  draw_the_ground();
  colour_the_way();
  place();
}
constinit crui::effect colours_follow{&colour_the_map, kept.map_dark};

constexpr auto map = crui::group(
  {
    .id                = "map",
    .scroll_dir        = "none",
    .style             = crui::look<"page">,
    .on_double_clicked = &tapped_twice,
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
    crui::collage(
      {.scale = crui::bind(drawn_size),
       .turn  = crui::bind(heading),
       .x     = crui::bind(at_x),
       .y     = crui::bind(at_y)},
      pictures, way
    )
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
  //! [aim]
  crui::label({
    .alt    = crui::bind(kept.map_dark),
    .hidden = crui::bind(aim_is_hidden),
    .text   = crui::glyph<"plus">,
    .style  = crui::look<"map-aim"> | control_icons | crui::text_ground(tok.color.map_ground) |
             crui::on("alt", crui::text_ground(tok.color.map_ground_dark)),
  }),
  //! [aim]
  crui::row(
    {
      .alt        = crui::bind(kept.map_dark),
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
      crui::painted(&paint_the_bars, heard, kept.map_dark)
    ),
    crui::label({.text = crui::bind(heard, "{}"), .style = label_text})
  ),
  crui::label({
    .alt    = crui::bind(kept.map_dark),
    .hidden = crui::bind(zoom_unsaid),
    .text   = crui::bind(zoom_said),
    .style  = crui::look<"map-zoom"> | label_text,
  }),
  crui::label({
    .alt    = crui::bind(kept.map_dark),
    .hidden = crui::bind(tiles_are_there),
    .text   = "NO TILES YET",
    .style  = crui::look<"map-cue"> | label_text,
  }),
  crui::column(
    {
      .clickable  = false,
      .hidden     = crui::bind(place_is_told),
      .scrollable = false,
      .size       = {crui::size_content, crui::size_content},
      .style      = crui::look<"map-none">,
    },
    crui::label(
      {.alt   = crui::bind(kept.map_dark),
       .text  = "NO PLACE YET",
       .style = crui::look<"map-note"> | label_text}
    ),
    crui::label(
      {.alt   = crui::bind(kept.map_dark),
       .text  = "Looking for satellites",
       .style = crui::look<"map-note-muted"> | caption_text}
    )
  ),
  crui::arc({
    .alt       = crui::bind(kept.map_dark),
    .bg_angles = {credit_from, credit_to},
    .clickable = false,
    .style     = crui::look<"map-rim"> | crui::style({.arc_rounded = false}),
  }),
  //! [credit]
  crui::widget<"arclabel">({
    .alt                   = crui::bind(kept.map_dark),
    .angle_size            = credit_size,
    .angle_start           = credit_from,
    .dir                   = "counter_clockwise",
    .radius                = tok.size.map_credit_radius->raw(),
    .text                  = "© OpenStreetMap",
    .text_horizontal_align = "center",
    .style = crui::look<"map-credit"> | caption_text | crui::text_ground(tok.color.map_ground) |
             crui::on("alt", crui::text_ground(tok.color.map_ground_dark)),
  }),
  //! [credit]
  menu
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
  colours_follow.start();  // draws the ground in the mode kept
  view_follows.start();
  place();  // hides the tiles that hold nothing yet, a place or none
  const auto face = page->get<"map">();
  crui::spawn(follow_the_fingers(face), face);
  crui::spawn(menu_of_the_map::follow_a_hold(face), face);
}

// A page that was kept comes back without its menu.
void look_again(crui::held<map>) { close_the_menu(); }

}  // namespace

constinit const crui::page map_page =
  crui::page_of<map, {.on_shown = &start, .on_front = &look_again}>;

void draw_on_the_map(const route& told_way, bool paused) {
  if (!told_way.held()) return way.hide();
  points_of_a_way on_the_map{way_zoom};
  way_starts   = on_the_map(told_way.line().front());
  way_is_muted = paused;
  colour_the_way();
  way.put(told_way.line() | std::views::transform([&](ground_place p) {
            const map_point at = on_the_map(p);
            return crui::point{
              static_cast<std::int32_t>(at.x - way_starts.x),
              static_cast<std::int32_t>(at.y - way_starts.y)
            };
          }));
  lay_the_way();
}

map_picture& map_tile(int slot) { return tiles[static_cast<std::size_t>(slot)]; }

void set_map_home(map_point where) {
  const map_point from = home;
  told                 = where;
  home                 = at_zoom(told, told.zoom + nearer - coarser());
  anchor               = {
                  .zoom = home.zoom,
                  .x    = home.x + (anchor.x - from.x),
                  .y    = home.y + (anchor.y - from.y),
  };
  placed = true;
  mark_the_place();
  place();
}

map_names map_names_chosen() { return names; }

void set_map_names(map_names chosen) {
  const map_point before = centre_now();
  const map_point from   = home;
  const int steps        = coarser();
  names                  = chosen;
  kept.street_names      = chosen;
  names_as_drawn         = chosen == map_names::as_drawn;
  names_half_again       = chosen == map_names::half_again;
  names_twice            = chosen == map_names::twice;
  if (placed) show_from(steps - coarser(), before, from);
}

void set_map_signal(signal_told said) {
  heard = crui::counter{said.heard};
  fixed = said.fix;
  mark_the_place();
}

map_point map_centre() { return centre_now(); }

void map_holds(int slot, tile which) {
  held[static_cast<std::size_t>(slot)] = {.which = which, .any = true, .dark = kept.map_dark.get()};
  place();
}

}  // namespace watch
