// The options of the route: two switches and the end of the route. The bezel moves the focus and a
// press switches the focused one; a finger switches the one it taps.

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

//! [options]
// What the wearer has chosen for the route.
constinit crui::state voice{false};
constinit crui::state no_tolls{true};

// A tile: the icon and the name of a choice. It is checked, and so filled, while the choice is on.
template <auto& On>
  requires crui::dependency<std::remove_cvref_t<decltype(On)>>
constexpr auto choice(crui::tree_node auto icon, const char* name) {
  return crui::button(
    {
      .checked    = crui::bind(On),
      .style      = crui::look<"tile">,
      .on_clicked = [] { On = !On.get(); },
    },
    icon,
    crui::label({.text = name, .style = label_text})
  );
}

constexpr auto choices = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tiles">},
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
    choice<voice>(crui::icon<"speaker-high">({.style = control_icons}), "VOICE"),
    choice<no_tolls>(crui::icon<"coins">({.style = control_icons}), "TOLLS")
  ),
  // The route ends, and with it the screen.
  crui::button(
    {.style = crui::look<"tile-wide">, .on_clicked = [] { current = screen::applications; }},
    crui::icon<"flag-checkered">({.style = control_icons}),
    crui::label({.text = "END ROUTE", .style = label_text})
  )
);
//! [options]

constexpr auto map_options = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped_down}, now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "ROUTE", .style = crui::look<"muted"> | label_text}), choices
  )
);

}  // namespace

bool tolls_are_avoided() { return no_tolls.get(); }

constinit const crui::page map_options_page = crui::page_of<map_options>;

}  // namespace watch
