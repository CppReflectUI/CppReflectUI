// The navigation: the distance to the next turn is the one number, and the ring is the way done.
// The route's guidance writes the values; here they stand still.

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

//! [navigation]
constinit crui::state to_the_turn{crui::counter{150}};  // metres
constinit crui::state way_done{crui::counter{64}};      // percent of the route
constexpr crui::counter whole_way{100};

constexpr auto navigation = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped_down},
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
    {.style = crui::look<"safe">, .on_clicked = [] { current = screen::map_options; }},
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
  )
);
//! [navigation]

}  // namespace

constinit const crui::page navigation_page = crui::page_of<navigation>;

}  // namespace watch
