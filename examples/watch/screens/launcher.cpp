// The launcher: fourteen applications laid like bricks on a grid larger than the face. The
// grid stands at one place, a state; where each tile is and how large it is drawn follow that
// place. A finger drags it freely, and an animation brings it to rest on the nearest tile. The
// tile at the centre is the choice.

#include "apps.hpp"
#include "carry.hpp"
#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../design/tile_glyphs.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/gesture.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

#include <cmath>
#include <cstdint>

namespace watch {
namespace {

using namespace crui::units;

//! [grid]
constexpr int last = last_app;

constexpr int across = tok.size.face->raw();
constexpr int tile   = tok.size.target->raw();

// The smallest a tile is drawn: 0.6 of its size.
constexpr int smallest = tile * 6 / 10;

// The point of the grid that stands at the centre of the face. A finger and an animation move it,
// and every tile follows.
constinit crui::state pan_x{grid_x(first_choice) * px};
constinit crui::state pan_y{grid_y(first_choice) * px};

// The tile that stands nearest to a point of the grid.
constexpr int nearest(std::int64_t x, std::int64_t y) {
  int best = 0;
  for (int at = 1; at <= last; ++at) {
    const auto far = [&](int tile_at) {  // in 64 bits: a flick may carry the point far off the grid
      const std::int64_t dx = grid_x(tile_at) - x;
      const std::int64_t dy = grid_y(tile_at) - y;
      return dx * dx + dy * dy;
    };
    if (far(at) < far(best)) best = at;
  }
  return best;
}

// The application nearest to the centre is the choice, also while the grid moves: it is the
// largest tile and shows its name, so an application is found by its icon and by its name.
struct application {
  int value;
};
constinit crui::computed chosen{
  [](crui::length x, crui::length y) { return application{nearest(x.raw(), y.raw())}; },
  pan_x,
  pan_y
};

// The application the grid is on its way to.
constinit crui::state heading{application{first_choice}};

// Where a tile stands on the face.
template <int At>
constinit crui::computed tile_x{
  [](crui::length pan) { return ((across - tile) / 2 + grid_x(At) - pan.raw()) * px; }, pan_x
};
template <int At>
constinit crui::computed tile_y{
  [](crui::length pan) { return ((across - tile) / 2 + grid_y(At) - pan.raw()) * px; }, pan_y
};

// How large a tile is: its own size at the centre, less with its distance from it. A whole number of pairs of
// pixels, so that the tile stays in the middle of its target. The tile has this width and height itself: a tile
// drawn at another scale is drawn twice, once at its own size and once scaled.
template <int At>
constinit crui::computed tile_side{
  [](crui::length x, crui::length y) {
    const double far = std::hypot(grid_x(At) - x.raw(), grid_y(At) - y.raw());
    const int side   = tile - static_cast<int>(far * tile / tok.layout.falloff->raw());
    return (side < smallest ? smallest : side) / 2 * 2 * px;
  },
  pan_x,
  pan_y
};

// The icon of a tile takes its share of the tile. The compiler draws a font for every two pixels from the
// icon of the smallest tile to that of a whole one, and the tile's size picks one: a glyph drawn at any size
// would go through a layer, as a scaled tile did.

template <int At>
constinit crui::computed icon_side{
  [](crui::length side) { return side.raw() * largest_icon / tile * px; }, tile_side<At>
};

template <int At>
constinit crui::computed is_chosen{[](application a) { return a.value == At; }, chosen};
template <int At>
constinit crui::computed is_aside{[](application a) { return a.value != At; }, chosen};
//! [grid]

//! [move]
// The grid comes to rest with the choice at the centre. A newer move takes over from where the
// grid stands. Both belong to the whole program: they end when the grid is there.
crui::task<> rest_x(int to) {
  co_await crui::animate(pan_x, to * px, *tok.duration.settle, *tok.ease.out);
}
crui::task<> rest_y(int to) {
  co_await crui::animate(pan_y, to * px, *tok.duration.settle, *tok.ease.out);
}

void choose(int at) {
  if (at < 0 || at > last) return;
  heading = application{at};
  crui::spawn(rest_x(grid_x(at)));
  crui::spawn(rest_y(grid_y(at)));
}

// A turn of the bezel goes to the next application, in reading order.
void turned(crui::counter steps) {
  const int to = heading.get().value + steps.value;
  choose(to < 0 ? 0 : to > last ? last : to);
}
//! [move]

//! [drag]
// A finger on the grid moves it freely, between its first and its last tile; a finger that stays
// within LVGL's limit of a scroll is a tap on its tile. When the finger leaves, the grid comes to
// rest on the tile nearest to where its speed would carry it: a flick goes a few tiles further.
// The task belongs to the grid: it ends with the page.
crui::task<> follow_the_finger(crui::obj grid) {
  for (;;) {
    const crui::drag_speed left_at = co_await crui::dragged(
      grid,
      {
        .x = crui::against_finger(pan_x, 0 * px, grid_x(long_row - 1) * px),
        .y = crui::against_finger(pan_y, 0 * px, grid_y(last) * px),
      }
    );
    choose(nearest(
      std::int64_t{pan_x.get().raw()} + carried(left_at.x),
      std::int64_t{pan_y.get().raw()} + carried(left_at.y)
    ));
  }
}
//! [drag]

//! [tile]
// A tile: the icon of an application, and its name while it is the choice. A finger on it brings
// it to the centre. What a finger uses is a target of full size around the tile, which is drawn
// smaller the further it stands from the centre.
template <int At, crui::detail::fixed Icon>
constexpr auto tile_of(const char* name) {
  return crui::group(
    {
      .scrollable = false,
      .x          = crui::bind(tile_x<At>),
      .y          = crui::bind(tile_y<At>),
      .style      = crui::look<"app-area">,
      .on_clicked = [] { choose(At); },
    },
    crui::group(
      {
        .checked    = crui::bind(is_chosen<At>),
        .clickable  = false,
        .height     = crui::bind(tile_side<At>),
        .scrollable = false,
        .width      = crui::bind(tile_side<At>),
        .style      = crui::look<"app">,
      },
      //! [tile_font]
      crui::icon<Icon>(
        {.style = crui::style({.text_font = crui::bind(tile_icons, icon_side<At>)}) |
                  crui::font_holds(tile_glyphs)}
      ),
      //! [tile_font]
      crui::label({.hidden = crui::bind(is_aside<At>), .text = name, .style = label_text})
    )
  );
}

//! [tile]

// A press of the bezel, or a finger at the centre, opens the choice in the place of the
// applications, so the way back from it is the face. The notifications are a home screen, beside
// the face.
void open_the_choice() {
  const screen opened = opens[static_cast<std::size_t>(chosen.get().value)];
  side                = opened == screen::home ? beside::notifications : beside::face;
  nav.replace(opened);
}

constexpr auto launcher = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"launcher">,
    .on_turned  = &turned,
  },
  crui::group(
    {.id = "grid", .scroll_dir = "none"}, tile_of<alerts, "bell">("ALERTS"),
    tile_of<map, "map-trifold">("MAP"), tile_of<music, "music-notes">("MUSIC"),
    tile_of<dates, "calendar">("AGENDA"), tile_of<sky, "cloud-sun">("SKY"),
    tile_of<timer, "hourglass">("TIMER"), tile_of<stopwatch, "timer">("STOP"),
    tile_of<alarm, "alarm">("ALARM"), tile_of<torch, "flashlight">("TORCH"),
    tile_of<breath, "wind">("BREATH"), tile_of<water, "drop">("WATER"),
    tile_of<dice, "dice-five">("DICE"), tile_of<sums, "calculator">("SUMS"),
    tile_of<about, "info">("ABOUT"),
    crui::button({.id = "choice", .style = crui::look<"choice">, .on_clicked = &open_the_choice})
  ),
  now
);

}  // namespace

// The finger is followed from the moment the page is built.
void start(crui::held<launcher> page) {
  const auto grid = page->get<"grid">();
  crui::spawn(follow_the_finger(grid), grid);
}

constinit const crui::page applications_page = crui::page_of<launcher, {.on_shown = &start}>;

int chosen_application() { return chosen.get().value; }
int heading_application() { return heading.get().value; }

}  // namespace watch
