// The launcher: thirty-five applications laid like bricks on a grid larger than the face. The
// grid stands at one place, a state; where each tile is and how large it is drawn follow that
// place. A finger drags it freely, and an animation brings it to rest on the nearest tile. The
// tile at the centre is the choice.

#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/gesture.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

#include <cmath>
#include <cstdint>
#include <limits>

namespace watch {
namespace {

using namespace crui::units;

//! [grid]
constexpr int columns = 7;
constexpr int rows    = 5;
constexpr int last    = columns * rows - 1;

constexpr int across = tok.size.face->raw();
constexpr int tile   = tok.size.target->raw();
constexpr int pitch  = tok.layout.pitch->raw();

// LVGL's number for a widget drawn at its own size, and the smallest a tile is drawn: 0.6 of it.
constexpr int full_size = 256;
constexpr int smallest  = full_size * 6 / 10;

// Where an application stands on the grid, in pixels from the first one. Every second row
// stands half a tile aside, as bricks do, so that a tile has six neighbours at nearly one distance.
constexpr int grid_x(int at) { return (at % columns) * pitch + ((at / columns) % 2) * pitch / 2; }
constexpr int grid_y(int at) { return (at / columns) * pitch; }

// The application at the centre: the choice. It starts in the middle of the grid.
struct application {
  int value;
};
constinit crui::state chosen{application{last / 2}};

// The point of the grid that stands at the centre of the face. An animation moves it to the
// choice, and every tile follows.
constinit crui::state pan_x{grid_x(last / 2) * px};
constinit crui::state pan_y{grid_y(last / 2) * px};

// Where a tile stands on the face.
template <int At>
constinit crui::computed tile_x{
  [](crui::length pan) { return ((across - tile) / 2 + grid_x(At) - pan.raw()) * px; }, pan_x
};
template <int At>
constinit crui::computed tile_y{
  [](crui::length pan) { return ((across - tile) / 2 + grid_y(At) - pan.raw()) * px; }, pan_y
};

// How large a tile is drawn: its own size at the centre, less with its distance from it.
template <int At>
constinit crui::computed tile_size{
  [](crui::length x, crui::length y) {
    const double far = std::hypot(grid_x(At) - x.raw(), grid_y(At) - y.raw());
    const int size   = full_size - static_cast<int>(far * full_size / tok.layout.falloff->raw());
    return crui::counter{size < smallest ? smallest : size};
  },
  pan_x,
  pan_y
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
  chosen = application{at};
  crui::spawn(rest_x(grid_x(at)));
  crui::spawn(rest_y(grid_y(at)));
}

// A turn of the bezel goes to the next application, in reading order.
void turned(crui::counter steps) {
  const int to = chosen.get().value + steps.value;
  choose(to < 0 ? 0 : to > last ? last : to);
}

// A swipe down that starts at the top edge leaves the launcher for the face.
void swiped_at_the_top(crui::swipe way) {
  if (way == crui::swipe::down) current = screen::face;
}
//! [move]

//! [drag]
// The tile that stands nearest to a point of the grid.
constexpr int nearest(int x, int y) {
  int best = 0;
  for (int at = 1; at <= last; ++at) {
    const auto far = [&](int tile_at) {
      const int dx = grid_x(tile_at) - x;
      const int dy = grid_y(tile_at) - y;
      return dx * dx + dy * dy;
    };
    if (far(at) < far(best)) best = at;
  }
  return best;
}

// How far the grid runs on in a direction when the finger left it at `speed`. The product is
// worked out in 64 bits: a speed is a whole number of 32 bits, and the time has no limit here.
constexpr std::int64_t milliseconds = 1000;
constexpr int carried(crui::per_second speed) {
  const std::int64_t way = std::int64_t{speed.value} * tok.duration.carry->ms / milliseconds;
  return static_cast<int>(way);
}
static_assert(carried({std::numeric_limits<std::int32_t>::max()}) > 0);
static_assert(carried({std::numeric_limits<std::int32_t>::min()}) < 0);

// A finger on the grid moves it freely, between its first and its last tile; a finger that stays
// within LVGL's limit of a scroll is a tap on its tile. When the finger leaves, the grid comes to
// rest on the tile nearest to where its speed would carry it: a flick goes a few tiles further.
// The task belongs to the grid: it ends with the page.
crui::task<> follow_the_finger(crui::obj grid) {
  for (;;) {
    const crui::drag_speed left_at = co_await crui::dragged(
      grid,
      {
        .x = crui::against_finger(pan_x, 0 * px, grid_x(2 * columns - 1) * px),
        .y = crui::against_finger(pan_y, 0 * px, grid_y(last) * px),
      }
    );
    choose(nearest(pan_x.get().raw() + carried(left_at.x), pan_y.get().raw() + carried(left_at.y)));
  }
}
//! [drag]

//! [tile]
// The applications that are built, by their place in the grid.
constexpr int mail  = 1;
constexpr int map   = 2;
constexpr int music = 5;
constexpr int dates = 8;

// What an application opens: a screen, or nothing while it is not built.
template <int At>
constexpr screen opened = screen::applications;
template <>
constexpr screen opened<mail> = screen::notification;
template <>
constexpr screen opened<map> = screen::navigation;
template <>
constexpr screen opened<music> = screen::media;
template <>
constexpr screen opened<dates> = screen::agenda;

// A tile: the icon of an application, and its name while it is the choice. A finger on it makes
// it the choice. One that opens nothing is drawn muted. What a finger uses is a target of full
// size around the tile, which is drawn smaller the further it stands from the centre.
template <int At>
constexpr auto app(crui::tree_node auto icon, const char* name) {
  constexpr bool built = opened<At> != screen::applications;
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
        .scrollable = false,
        .style      = (built ? crui::look<"app"> : crui::look<"app app-off">) |
                 crui::style({.transform_scale = crui::bind(tile_size<At>)}),
      },
      icon,
      crui::label({.hidden = crui::bind(is_aside<At>), .text = name, .style = label_text})
    )
  );
}

template <crui::detail::fixed Name>
constexpr auto icon = crui::icon<Name>({.style = control_icons});
//! [tile]

// A press of the bezel, or a finger at the centre, opens the choice.
void open_the_choice() {
  switch (chosen.get().value) {
    case mail:
      current = opened<mail>;
      break;
    case map:
      current = opened<map>;
      break;
    case music:
      current = opened<music>;
      break;
    case dates:
      current = opened<dates>;
      break;
    default:
      break;
  }
}

constexpr auto launcher = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"launcher">,
    .on_turned  = &turned,
  },
  crui::group(
    {.id = "grid", .scroll_dir = "none"}, app<0>(icon<"phone">, "CALL"),
    app<1>(icon<"envelope">, "MAIL"), app<2>(icon<"map-trifold">, "MAP"),
    app<3>(icon<"credit-card">, "PAY"), app<4>(icon<"person-simple-run">, "RUN"),
    app<5>(icon<"music-notes">, "MUSIC"), app<6>(icon<"clock">, "TIME"),
    app<7>(icon<"house">, "HOME"), app<8>(icon<"calendar">, "AGENDA"), app<9>(icon<"gear">, "SET"),
    app<10>(icon<"camera">, "PHOTO"), app<11>(icon<"moon">, "SLEEP"),
    app<12>(icon<"heartbeat">, "PULSE"), app<13>(icon<"timer">, "TIMER"),
    app<14>(icon<"alarm">, "ALARM"), app<15>(icon<"note-pencil">, "NOTES"),
    app<16>(icon<"cloud-sun">, "SKY"), app<17>(icon<"magnifying-glass">, "FIND"),
    app<18>(icon<"flashlight">, "TORCH"), app<19>(icon<"microphone">, "VOICE"),
    app<20>(icon<"calculator">, "SUMS"), app<21>(icon<"key">, "KEYS"),
    app<22>(icon<"newspaper">, "NEWS"), app<23>(icon<"airplane">, "TRIPS"),
    app<24>(icon<"book-open">, "BOOKS"), app<25>(icon<"radio">, "RADIO"),
    app<26>(icon<"bicycle">, "BIKE"), app<27>(icon<"waves">, "SWIM"),
    app<28>(icon<"mountains">, "HIKE"), app<29>(icon<"lamp">, "LAMP"),
    app<30>(icon<"door">, "DOOR"), app<31>(icon<"car">, "CAR"), app<32>(icon<"drop">, "WATER"),
    app<33>(icon<"wind">, "BREATH"), app<34>(icon<"barbell">, "COACH"),
    crui::button({.id = "choice", .style = crui::look<"choice">, .on_clicked = &open_the_choice})
  ),
  crui::group({.scroll_dir = "none", .style = crui::look<"edge">, .on_swiped = &swiped_at_the_top}),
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

}  // namespace watch
