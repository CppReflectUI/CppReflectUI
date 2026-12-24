// The options of the route: on foot or by bike, and the end of the route. The bezel moves the focus and a press
// chooses the focused one; a finger chooses the one it taps. Below stands whose data a route is made of, as its
// licence and the service ask.

#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

#include <type_traits>

namespace watch {
namespace {

using namespace crui::units;

// The way the wearer goes, as each tile follows it.
constinit crui::computed on_foot{[](travel how) { return how == travel::on_foot; }, kept.goes};
constinit crui::computed by_bike{[](travel how) { return how == travel::by_bike; }, kept.goes};

//! [options]
// A tile: the icon and the name of a choice. It is checked, and so filled, while the choice is on.
template <auto& On, travel How>
  requires crui::dependency<std::remove_cvref_t<decltype(On)>>
constexpr auto choice(crui::tree_node auto icon, const char* name) {
  return crui::button(
    {
      .checked    = crui::bind(On),
      .style      = crui::look<"tile">,
      .on_clicked = [] { choose_travel(How); },
    },
    icon,
    crui::label({.text = name, .style = label_text})
  );
}

constexpr auto choices = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tiles">},
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
    choice<on_foot, travel::on_foot>(
      crui::icon<"person-simple-walk">({.style = control_icons}), "WALK"
    ),
    choice<by_bike, travel::by_bike>(crui::icon<"bicycle">({.style = control_icons}), "BIKE")
  ),
  // The route ends, and with it the screen.
  crui::button(
    {.style = crui::look<"tile-wide">, .on_clicked = [] { end_the_route(), show_the_face(); }},
    crui::icon<"flag-checkered">({.style = control_icons}),
    crui::label({.text = "END ROUTE", .style = label_text})
  )
);
//! [options]

constexpr auto map_options = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &not_a_tap}, now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "ROUTE", .style = crui::look<"muted"> | label_text}), choices,
    crui::label({
      .text  = "© OpenStreetMap contributors (ODbL)\nRoute: FOSSGIS",
      .style = crui::look<"credit-lines"> | caption_text,
    })
  )
);

}  // namespace

constinit const crui::page map_options_page = crui::page_of<map_options>;

}  // namespace watch
