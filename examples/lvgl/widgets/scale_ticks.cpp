#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// Longer and thicker major ticks.
constexpr auto major =
  crui::style({.length = tok.scale.major_length, .line_width = tok.scale.major_width});

// The same scale with 5, 11 and 21 ticks: the more ticks, the more minor ones between the majors.
constexpr auto ui = crui::group(
  {.flex_flow = "column",
   .style     = crui::style({
         .flex_main_place  = "space_evenly",
         .flex_track_place = "center",
         .pad_row          = tok.scale.row_gap,
   })},
  crui::widget<"scale">({
    .label_show       = true,
    .major_tick_every = 2,
    .max_value        = 100,
    .min_value        = 0,
    .mode             = "horizontal_bottom",
    .size             = {260 * px, 30 * px},
    .total_tick_count = 5,
    .style_indicator  = major,
  }),
  crui::widget<"scale">({
    .label_show       = true,
    .major_tick_every = 5,
    .max_value        = 100,
    .min_value        = 0,
    .mode             = "horizontal_bottom",
    .size             = {260 * px, 30 * px},
    .total_tick_count = 11,
    .style_indicator  = major,
  }),
  crui::widget<"scale">({
    .label_show       = true,
    .major_tick_every = 4,
    .max_value        = 100,
    .min_value        = 0,
    .mode             = "horizontal_bottom",
    .size             = {260 * px, 30 * px},
    .total_tick_count = 21,
    .style_indicator  = major,
  })
);

}  // namespace

void widgets::scale_ticks(crui::obj screen) { crui::place<ui>(screen); }
