#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

constexpr auto caption =
  crui::style({.text_color = tok.caption.text}) |
  crui::contrast_unchecked<"LVGL's example lays the caption on the indicator">;

constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  // Horizontal, with a range that does not start at zero.
  crui::slider(
    {
      .max_value = 80,
      .min_value = -20,
      .size      = {90 * pct, 20 * px},
      .value     = {35, false},
      .style     = original_sizes,
    },
    crui::label({
      .align = "center",
      .text  = "Horizontal",
      .style = caption,
    })
  ),
  // Vertical because it says so.
  crui::slider(
    {
      .max_value   = 100,
      .min_value   = 0,
      .orientation = "vertical",
      .size        = {20 * px, 130 * px},
      .value       = {60, false},
      .style       = original_sizes,
    },
    crui::label({
      .align = "center",
      .text  = "V\ne\nr",
      .style = caption | crui::style({.text_align = "center"}),
    })
  )
);

}  // namespace

void widgets::slider_value_range_orientation(crui::obj screen) { crui::place<ui>(screen); }
