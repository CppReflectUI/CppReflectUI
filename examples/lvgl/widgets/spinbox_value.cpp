#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// A spinbox from 0 to 100 that changes by 3 with each press of an arrow.
constexpr auto ui = crui::group(
  crui::label({
    .align = "center",
    .text  = "Use the arrow keys to change the value",
    .y     = -50 * px,
  }),
  crui::widget<"spinbox">({
    .align       = "center",
    .digit_count = 3,
    .max_value   = 100,
    .min_value   = 0,
    .step        = 3,
    .value       = 25,
    .width       = 160 * px,
    .style       = original_sizes,
  })
);

}  // namespace

void widgets::spinbox_value(crui::obj screen) { crui::place<ui>(screen); }
