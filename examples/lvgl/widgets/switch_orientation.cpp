#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// The same switch lying down and standing up, both switched on.
constexpr auto lying = crui::toggle({
  .checked     = true,
  .orientation = "horizontal",
  .size        = {60 * px, 30 * px},
  .style       = original_sizes,
});

constexpr auto standing = crui::toggle({
  .checked     = true,
  .orientation = "vertical",
  .size        = {30 * px, 60 * px},
  .style       = original_sizes,
});

}  // namespace

// The screen itself is the row, as in the C example: the gap between the switches
// is the one the theme gives a screen. A tree has one root, so each switch is its own.
void widgets::switch_orientation(crui::obj screen) {
  screen.set(
    {.flex_flow = "row", .style = spread_out | crui::style({.flex_cross_place = "center"})}
  );
  crui::place<lying>(screen);
  crui::place<standing>(screen);
}
