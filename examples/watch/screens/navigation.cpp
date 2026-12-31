// The navigation: the distance to the next turn is the one number, and the ring is the way done. While there is
// no route to follow the page says why. The guidance decides all of it (guidance.hpp); a platform tells it where the
// wearer stands and what the route service answered.

#include "menu.hpp"
#include "now.hpp"
#include "pages.hpp"
#include "route_keys.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../guidance.hpp"
#include "../guidance_words.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>
#include <crui/task.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <utility>

namespace watch {
namespace {

using namespace crui::units;

// A long press shows the way back to the map and the keys of the route, in the place of the guidance.
constinit crui::state menu_is_hidden{true};
constinit crui::state guidance_is_hidden{false};
using menu_of_the_route = held_menu<menu_is_hidden, guidance_is_hidden>;
void show_the_map_again() {
  menu_of_the_route::close();
  nav.replace(screen::map);
}

// What the page shows of the guidance: a picture, a number with its unit or none, a line and a smaller one.
constinit crui::state<const char*> picture{crui::glyph<"signpost">};
constinit crui::state picture_is_quiet{true};
constinit crui::state no_number{true};
constinit crui::state<const char*> number{""};
constinit crui::state<const char*> unit{""};
constinit crui::state<const char*> says{""};
constinit crui::state<const char*> helps{""};
constinit crui::state way_done{crui::counter{0}};  // percent of the route
constinit crui::state no_ring{true};
constexpr crui::counter whole_way{100};

//! [navigation]
constexpr auto navigation = crui::group(
  {.id = "navigation", .scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &not_a_tap},
  crui::arc({
    .bg_angles = {0 * crui::deg, 360 * crui::deg},
    .clickable = false,
    .hidden    = crui::bind(no_ring),
    .range     = {0, whole_way.value},
    .rotation  = 270 * crui::deg,
    .value     = crui::bind(way_done),
    .style     = crui::look<"ring"> | crui::style({.arc_rounded = false}) |
             crui::on("indicator", {.arc_rounded = false}),
  }),
  now,
  crui::group(
    // A tap on the guidance shows the choices over the route.
    {.id               = "guidance",
     .hidden           = crui::bind(guidance_is_hidden),
     .style            = crui::look<"safe">,
     .on_short_clicked = [] { nav.replace(screen::map_options); }},
    crui::label({
      .checked = crui::bind(picture_is_quiet),
      .text    = crui::bind(picture),
      .style   = crui::look<"turn"> | turn_icons,
    }),
    crui::group(
      {
        .hidden = crui::bind(no_number),
        .size   = {crui::size_content, crui::size_content},
        .style  = crui::look<"reading-row">,
      },
      crui::label({.text = crui::bind(number), .style = distance_text}),
      crui::label({.text = crui::bind(unit), .style = crui::look<"unit"> | label_text})
    ),
    crui::label({
      .long_mode = "dots",
      .text      = crui::bind(says),
      .style     = crui::look<"street"> | title_text,
    }),
    crui::label({.text = crui::bind(helps), .style = crui::look<"muted"> | caption_text})
  ),
  crui::column(
    {
      .hidden     = crui::bind(menu_is_hidden),
      .scrollable = false,
      .style      = crui::look<"map-menu">,
      .on_clicked = &menu_of_the_route::close,
    },
    crui::row(
      {.clickable  = false,
       .scrollable = false,
       .size       = {crui::size_content, crui::size_content},
       .style      = crui::look<"map-keys">},
      pause_key<&menu_of_the_route::close>(crui::look<"tile">),
      crui::button(
        {.style = crui::look<"tile">, .on_clicked = &show_the_map_again},
        crui::icon<"map-trifold">({.style = control_icons}),
        crui::label({.text = "MAP", .style = label_text})
      ),
      stop_key<&menu_of_the_route::close>(crui::look<"tile">)
    )
  )
);
//! [navigation]

// The guidance and its clock, which goes on by a second each second.
constinit guide leader;
constinit guide::moment time_now{};
constinit ground_place goal{};

// What the page says while there is no route to follow.
struct notice {
  guidance when;
  const char* picture;
  const char* says;
  const char* helps;
};
constexpr notice notices[]{
  {guidance::none, crui::glyph<"signpost">, "No route", "Hold the map, then GO HERE"},
  {guidance::paused, crui::glyph<"pause">, "Paused", "Hold, then GO ON"},
  {guidance::no_place, crui::glyph<"crosshair">, "No place yet", "Looking for satellites"},
  {guidance::from_the_last_place,
   crui::glyph<"crosshair">,
   "From the last place",
   "Looking for satellites"},
  {guidance::asking,
   crui::glyph<"hourglass">,
   "Asking for a route",
   "© OpenStreetMap contributors"},
  {guidance::no_connection, crui::glyph<"wifi-slash">, "No connection", "The watch asks again"},
  {guidance::no_way, crui::glyph<"prohibit">, "No route found", "Try a place near a road"},
  {guidance::there, crui::glyph<"flag-checkered">, "You are there", "Tap for the options"},
};

// In the order of `turn_kind`.
constexpr const char* turn_pictures[]{
  crui::glyph<"arrow-up">,
  crui::glyph<"arrows-clockwise">,
  crui::glyph<"arrow-up-left">,
  crui::glyph<"arrow-bend-up-left">,
  crui::glyph<"arrow-down-left">,
  crui::glyph<"arrow-up-right">,
  crui::glyph<"arrow-bend-up-right">,
  crui::glyph<"arrow-down-right">,
  crui::glyph<"arrow-u-down-left">,
  crui::glyph<"flag-checkered">,
};
static_assert(std::size(turn_pictures) == std::to_underlying(turn_kind::arrive) + 1);

void show(const notice& told) {
  const bool there = told.when == guidance::there;
  picture          = told.picture;
  picture_is_quiet = !there;
  no_number        = true;
  says             = told.says;
  helps            = told.helps;
  no_ring          = !there;
  way_done         = there ? whole_way : crui::counter{0};
}

void show_the_number(metres far) {
  static constinit distance_words words;
  words     = in_words(far);
  number    = words.number;
  unit      = words.unit;
  no_number = false;
}

void show_the_way(const route_progress& on, bool off) {
  static constinit char rest[sizeof "Arrive 00:00, 999.0 km"];
  const turn_kind kind  = on.next != nullptr ? on.next->kind : turn_kind::arrive;
  const char* const way = on.next != nullptr ? on.next->street : "";
  picture_is_quiet      = off;
  picture               = off ? crui::glyph<"signpost"> : turn_pictures[std::to_underlying(kind)];
  says                  = off ? "Off the route" : *way != 0 ? way : words_of(kind);
  show_the_number(off ? on.aside : on.next != nullptr ? on.to_next : on.left);
  write_the_rest(clock.get(), on.time_left, on.left, rest);
  helps           = rest;
  no_ring         = false;
  const int whole = std::max(on.done.value + on.left.value, 1);
  way_done = crui::counter{static_cast<int>(std::int64_t{on.done.value} * whole_way.value / whole)};
}

void show_the_guidance() {
  const guidance status = leader.status(time_now);
  for (const notice& told : notices)
    if (told.when == status) return show(told);
  show_the_way(leader.progress(), status == guidance::off_the_way);
}

crui::task<> count_the_time() {
  for (;;) {
    co_await crui::sleep(1000 * ms);
    time_now += std::chrono::seconds{1};
    if (guided.get()) show_the_guidance();
  }
}

void start(crui::held<navigation> page) {
  const auto ground   = page->get<"navigation">();
  const auto guidance = page->get<"guidance">();
  crui::spawn(menu_of_the_route::follow_a_hold(ground), ground);
  crui::spawn(menu_of_the_route::follow_a_hold(guidance), guidance);
}
// A page that was kept comes back without its menu.
void look_again(crui::held<navigation>) { menu_of_the_route::close(); }

}  // namespace

constinit const crui::page navigation_page =
  crui::page_of<navigation, {.on_shown = &start, .on_front = &look_again}>;

void go_to(ground_place where) {
  goal         = where;
  guided       = true;
  route_paused = false;
  leader.go(goal, kept.goes.get());
  draw_on_the_map(leader.way(), route_paused.get());
  show_the_guidance();
}
void end_the_route() {
  guided       = false;
  route_paused = false;
  leader.end();
  draw_on_the_map(leader.way(), route_paused.get());
  show_the_guidance();
}
void pause_the_route(bool paused) {
  route_paused = paused;
  paused ? leader.pause() : leader.go_on(time_now);
  draw_on_the_map(leader.way(), paused);
  show_the_guidance();
}
// Another way to go there asks for another route.
void choose_travel(travel how) {
  if (kept.goes.get() == how) return;
  kept.goes = how;
  if (guided.get()) go_to(goal);
}
void set_the_place(ground_place live) {
  leader.stands_at(live, time_now);
  if (guided.get()) show_the_guidance();
}
void set_the_kept_place(std::optional<ground_place> last) {
  if (leader.was_at(last) && guided.get()) show_the_guidance();
}
std::optional<route_request> take_a_route_request() { return leader.take_request(time_now); }
void set_the_route(
  std::span<const ground_place> line, std::span<const route_turn> turns, std::chrono::seconds takes
) {
  leader.answered(answer::a_route, time_now, line, turns, takes);
  draw_on_the_map(leader.way(), route_paused.get());
  show_the_guidance();
}
void set_no_route(answer why) {
  leader.answered(why, time_now);
  show_the_guidance();
}
void follow_the_guidance() {
  show_the_guidance();
  crui::spawn(count_the_time());  // belongs to the whole program
}

}  // namespace watch
