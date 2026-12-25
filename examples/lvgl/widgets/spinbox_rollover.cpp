#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// Past 23 the value wraps to 0, and below 0 it wraps to 23.
constexpr auto ui = crui::group(
  crui::label({
    .align = "center",
    .text  = "Use the arrow keys to change the value",
    .y     = -50 * px,
  }),
  crui::widget<"spinbox">({
    .align       = "center",
    .digit_count = 2,
    .max_value   = 23,
    .min_value   = 0,
    .rollover    = true,
    .step        = 1,
    .value       = 22,
    .width       = 160 * px,
    .style       = original_sizes,
  })
);

}  // namespace

void widgets::spinbox_rollover(crui::obj screen) { crui::place<ui>(screen); }
