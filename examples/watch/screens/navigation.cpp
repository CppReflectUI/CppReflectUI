// The navigation: the distance to the next turn is the one number, and the ring is the way done.
// The route's guidance writes the values; here they stand still.

#include "menu.hpp"
#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

namespace watch {
namespace {

using namespace crui::units;

// A long press shows the way back to the map, in the place of the guidance.
constinit crui::state menu_is_hidden{true};
constinit crui::state guidance_is_hidden{false};
using menu_of_the_route = held_menu<menu_is_hidden, guidance_is_hidden>;
void show_the_map_again() {
  menu_of_the_route::close();
  nav.replace(screen::map);
}

//! [navigation]
constinit crui::state to_the_turn{crui::counter{150}};  // metres
constinit crui::state way_done{crui::counter{64}};      // percent of the route
constexpr crui::counter whole_way{100};

constexpr auto navigation = crui::group(
  {.id = "navigation", .scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &not_a_tap},
  crui::arc({
    .bg_angles = {0 * crui::deg, 360 * crui::deg},
    .clickable = false,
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
    crui::icon<"arrow-bend-up-right">({.style = crui::look<"turn"> | turn_icons}),
    crui::group(
      {
        .clickable = false,
        .size      = {crui::size_content, crui::size_content},
        .style     = crui::look<"reading-row">,
      },
      crui::label({.text = crui::bind(to_the_turn, "{}"), .style = distance_text}),
      crui::label({.text = "M", .style = crui::look<"unit"> | label_text})
    ),
    crui::label({.text = "KING STREET", .style = title_text}),
    crui::label({.text = "Arrive 10:24, 3.1 km", .style = crui::look<"muted"> | caption_text})
  ),
  crui::column(
    {
      .hidden     = crui::bind(menu_is_hidden),
      .scrollable = false,
      .style      = crui::look<"map-menu">,
      .on_clicked = &menu_of_the_route::close,
    },
    crui::button(
      {.style = crui::look<"tile">, .on_clicked = &show_the_map_again},
      crui::icon<"map-trifold">({.style = control_icons}),
      crui::label({.text = "MAP", .style = label_text})
    )
  )
);
//! [navigation]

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

}  // namespace watch
