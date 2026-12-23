#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

constexpr auto caption =
  crui::style({.text_color = tok.caption.text}) |
  crui::contrast_unchecked<"LVGL's example lays the caption on the indicator">;

// The usual range from 0 to 100, and one that does not start at zero.
constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::bar(
    {
      .max_value = 100,
      .min_value = 0,
      .size      = {90 * pct, 20 * px},
      .value     = {30, false},
    },
    crui::label({
      .align = "center",
      .text  = "0..100",
      .style = caption,
    })
  ),
  crui::bar(
    {
      .max_value = 80,
      .min_value = -20,
      .size      = {90 * pct, 20 * px},
      .value     = {35, false},
    },
    crui::label({
      .align = "center",
      .text  = "-20..80",
      .style = caption,
    })
  )
);

}  // namespace

void widgets::bar_value_range(crui::obj screen) { crui::place<ui>(screen); }
