#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// The line along the scale.
constexpr auto axis =
  crui::style({.line_color = tok.scale.axis, .line_width = tok.scale.axis_width});

// The minor ticks.
constexpr auto minor =
  crui::style({.line_color = tok.scale.minor, .line_width = tok.scale.minor_width});

// The major ticks and their labels: in the accent color, and the labels tilted.
constexpr auto accent = crui::style({
  .line_color         = tok.scale.accent,
  .line_width         = tok.scale.accent_width,
  .pad_bottom         = tok.scale.label_pad,
  .text_color         = tok.scale.accent,
  .transform_rotation = tok.scale.label_tilt,
});

constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::widget<"scale">({
    .label_show       = true,
    .major_tick_every = 4,
    .max_value        = 100,
    .min_value        = 0,
    .mode             = "horizontal_bottom",
    .size             = {280 * px, 80 * px},
    .total_tick_count = 21,
    .style            = axis,
    .style_indicator  = accent,
    .style_items      = minor,
  })
);

}  // namespace

void widgets::scale_styling(crui::obj screen) { crui::place<ui>(screen); }
