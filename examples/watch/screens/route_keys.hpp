#pragma once

// The keys that a menu over the map and one over the guidance have in common: the route rests or goes on, and
// it stops. They turn dark with the map (their `alt` state), which only a look with an `alt` layer shows.

#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/icons.hpp>

namespace watch {

inline constinit crui::computed no_route{[](bool on_a_route) { return !on_a_route; }, guided};
inline constinit crui::computed pause_picture{
  [](bool paused) { return paused ? crui::glyph<"play"> : crui::glyph<"pause">; }, route_paused
};
inline constinit crui::computed pause_word{
  [](bool paused) { return paused ? "GO ON" : "PAUSE"; }, route_paused
};

//! [route-keys]
// A key of `look`, there while a route is held. `Close` closes the menu it stands in.
template <void (*Close)()>
constexpr auto pause_key(crui::style_value auto look) {
  return crui::button(
    {
      .alt        = crui::bind(kept.map_dark),
      .hidden     = crui::bind(no_route),
      .style      = look,
      .on_clicked = [] { Close(), pause_the_route(!route_paused.get()); },
    },
    crui::label({.text = crui::bind(pause_picture), .style = control_icons}),
    crui::label({.text = crui::bind(pause_word), .style = label_text})
  );
}
template <void (*Close)()>
constexpr auto stop_key(crui::style_value auto look) {
  return crui::button(
    {
      .alt        = crui::bind(kept.map_dark),
      .hidden     = crui::bind(no_route),
      .style      = look,
      .on_clicked = [] { Close(), end_the_route(); },
    },
    crui::icon<"stop">({.style = control_icons}),
    crui::label({.text = "STOP", .style = label_text})
  );
}
//! [route-keys]

}  // namespace watch
