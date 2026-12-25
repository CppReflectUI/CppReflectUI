#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

constexpr auto caption =
  crui::style({.text_color = tok.caption.text}) |
  crui::contrast_unchecked<"LVGL's example lays the caption on the indicator">;

// The same value on a slider that runs from 0 to 100, and on one that runs from
// 100 down to 0: a larger minimum than maximum turns the direction around.
constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::slider(
    {
      .max_value = 100,
      .min_value = 0,
      .size      = {90 * pct, 20 * px},
      .value     = {30, false},
      .style     = original_sizes,
    },
    crui::label({
      .align = "center",
      .text  = "0..100",
      .style = caption,
    })
  ),
  crui::slider(
    {
      .max_value = 0,
      .min_value = 100,
      .size      = {90 * pct, 20 * px},
      .value     = {30, false},
      .style     = original_sizes,
    },
    crui::label({
      .align = "center",
      .text  = "100..0",
      .style = caption,
    })
  )
);

}  // namespace

void widgets::slider_reversed_direction(crui::obj screen) { crui::place<ui>(screen); }
