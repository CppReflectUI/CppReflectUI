#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// The same value drawn three ways: from the start, from the end, and from the middle.
constexpr auto normal = crui::arc(
  {
    .mode  = "normal",
    .size  = {95 * px, 95 * px},
    .value = 75,
  },
  crui::label({.align = "center", .text = "normal"})
);

constexpr auto reverse = crui::arc(
  {
    .mode  = "reverse",
    .size  = {95 * px, 95 * px},
    .value = 75,
  },
  crui::label({.align = "center", .text = "rev."})
);

constexpr auto symmetrical = crui::arc(
  {
    .mode  = "symmetrical",
    .size  = {95 * px, 95 * px},
    .value = 75,
  },
  crui::label({.align = "center", .text = "sym."})
);

}  // namespace

// The screen itself is the row, as in the C example: the gap between the arcs is
// the one the theme gives a screen. A tree has one root, so each arc is its own.
void widgets::arc_mode(crui::obj screen) {
  screen.set({.flex_flow = "row", .style = spread_out});
  crui::place<normal>(screen);
  crui::place<reverse>(screen);
  crui::place<symmetrical>(screen);
}
