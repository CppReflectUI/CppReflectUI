#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

constexpr auto caption =
  crui::style({.text_color = tok.caption.text}) |
  crui::contrast_unchecked<"LVGL's example lays the caption on the indicator">;

// A slider filled from its start, one filled from zero in the middle, and one with
// two knobs for a range. The second number of .value says whether the change is animated.
constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::slider(
    {
      .max_value = 100,
      .min_value = 0,
      .mode      = "normal",
      .size      = {90 * pct, 20 * px},
      .value     = {70, false},
      .style     = original_sizes,
    },
    crui::label({
      .align = "center",
      .text  = "Normal",
      .style = caption,
    })
  ),
  crui::slider(
    {
      .max_value = 100,
      .min_value = -100,
      .mode      = "symmetrical",
      .size      = {90 * pct, 20 * px},
      .value     = {45, false},
      .style     = original_sizes,
    },
    crui::label({
      .align = "center",
      .text  = "Symmetrical",
      .style = caption,
    })
  ),
  crui::slider(
    {
      .max_value   = 100,
      .min_value   = 0,
      .mode        = "range",
      .size        = {90 * pct, 20 * px},
      .start_value = {25, false},
      .value       = {80, false},
      .style       = original_sizes,
    },
    crui::label({
      .align = "center",
      .text  = "Range",
      .style = caption,
    })
  )
);

}  // namespace

void widgets::slider_modes(crui::obj screen) { crui::place<ui>(screen); }
