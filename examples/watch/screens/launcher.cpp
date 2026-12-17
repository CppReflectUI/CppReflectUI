// The launcher: thirty-five applications laid like bricks on a grid larger than the face. The
// grid stands at one place, a state; where each tile is and how large it is drawn follow that
// place. A finger drags it freely, and an animation brings it to rest on the nearest tile. The
// tile at the centre is the choice.

#include "carry.hpp"
#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/font.hpp>
#include <crui/gesture.hpp>
#include <crui/icons.hpp>
#include <crui/icons_font.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

#include <cmath>
#include <cstdint>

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

// The smallest a tile is drawn: 0.6 of its size.
constexpr int smallest = tile * 6 / 10;

// Where an application stands on the grid, in pixels from the first one. Every second row
// stands half a tile aside, as bricks do, so that a tile has six neighbours at nearly one distance.
constexpr int grid_x(int at) { return (at % columns) * pitch + ((at / columns) % 2) * pitch / 2; }
constexpr int grid_y(int at) { return (at / columns) * pitch; }

// The point of the grid that stands at the centre of the face. A finger and an animation move it,
// and every tile follows.
constinit crui::state pan_x{grid_x(last / 2) * px};
constinit crui::state pan_y{grid_y(last / 2) * px};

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

// The application the grid is on its way to. It starts in the middle of the grid.
constinit crui::state heading{application{last / 2}};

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
constexpr int icon_l        = tok.size.icon_l->raw();
constexpr int icon_smallest = icon_l * smallest / tile / 2 * 2;

// The applications' icons: the font draws only these.
constexpr auto tile_icons = crui::font<crui::icons::phosphor_bold_ttf>.sizes(
  icon_smallest * px, icon_l * px,
  crui::glyphs<
    "airplane", "alarm", "barbell", "bicycle", "book-open", "calculator", "calendar", "camera",
    "car", "clock", "cloud-sun", "credit-card", "door", "drop", "envelope", "flashlight", "gear",
    "heartbeat", "house", "key", "lamp", "magnifying-glass", "map-trifold", "microphone", "moon",
    "mountains", "music-notes", "newspaper", "note-pencil", "person-simple-run", "phone", "radio",
    "timer", "waves", "wind">
);

template <int At>
constinit crui::computed icon_side{
  [](crui::length side) { return side.raw() * icon_l / tile * px; }, tile_side<At>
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

// A swipe down that starts at the top edge leaves the launcher for the face.
void swiped_at_the_top(crui::swipe way) {
  if (way == crui::swipe::down) current = screen::face;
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
        .x = crui::against_finger(pan_x, 0 * px, grid_x(2 * columns - 1) * px),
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

// A tile: the icon of an application, and its name while it is the choice. A finger on it brings
// it to the centre. One that opens nothing is drawn muted. What a finger uses is a target of full
// size around the tile, which is drawn smaller the further it stands from the centre.
template <int At, crui::detail::fixed Icon>
constexpr auto app(const char* name) {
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
        .height     = crui::bind(tile_side<At>),
        .scrollable = false,
        .width      = crui::bind(tile_side<At>),
        .style      = built ? crui::look<"app"> : crui::look<"app app-off">,
      },
      crui::icon<Icon>(
        {.style = crui::style({.text_font = crui::bind(tile_icons, icon_side<At>)})}
      ),
      crui::label({.hidden = crui::bind(is_aside<At>), .text = name, .style = label_text})
    )
  );
}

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
    {.id = "grid", .scroll_dir = "none"}, app<0, "phone">("CALL"), app<1, "envelope">("MAIL"),
    app<2, "map-trifold">("MAP"), app<3, "credit-card">("PAY"), app<4, "person-simple-run">("RUN"),
    app<5, "music-notes">("MUSIC"), app<6, "clock">("TIME"), app<7, "house">("HOME"),
    app<8, "calendar">("AGENDA"), app<9, "gear">("SET"), app<10, "camera">("PHOTO"),
    app<11, "moon">("SLEEP"), app<12, "heartbeat">("PULSE"), app<13, "timer">("TIMER"),
    app<14, "alarm">("ALARM"), app<15, "note-pencil">("NOTES"), app<16, "cloud-sun">("SKY"),
    app<17, "magnifying-glass">("FIND"), app<18, "flashlight">("TORCH"),
    app<19, "microphone">("VOICE"), app<20, "calculator">("SUMS"), app<21, "key">("KEYS"),
    app<22, "newspaper">("NEWS"), app<23, "airplane">("TRIPS"), app<24, "book-open">("BOOKS"),
    app<25, "radio">("RADIO"), app<26, "bicycle">("BIKE"), app<27, "waves">("SWIM"),
    app<28, "mountains">("HIKE"), app<29, "lamp">("LAMP"), app<30, "door">("DOOR"),
    app<31, "car">("CAR"), app<32, "drop">("WATER"), app<33, "wind">("BREATH"),
    app<34, "barbell">("COACH"),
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
int heading_application() { return heading.get().value; }

}  // namespace watch
