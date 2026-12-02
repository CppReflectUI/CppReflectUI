#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// A position on the arc's scale, which runs from -20 to 220.
struct scale_value {
  std::int32_t value;
};

// One difference from the C example: that one limits its subject to 0..100, so
// dragging the arc past 100 puts it back to 100. A state has no limits, so here
// the arc can be dragged over its whole scale.
constinit crui::state reading{scale_value{50}};

constexpr auto ui = crui::group(
  {.flex_flow = "row", .style = spread_out}, crui::arc(
                                               {
                                                 .bg_end_angle   = 45 * deg,
                                                 .bg_start_angle = 135 * deg,
                                                 .max_value      = 220,
                                                 .min_value      = -20,
                                                 .size           = {120 * px, 120 * px},
                                                 .value          = crui::bind(reading),
                                               },
                                               crui::label({
                                                 .align = "center",
                                                 .text  = crui::bind(reading, "{}"),
                                                 .y     = -10 * px,
                                               }),
                                               crui::label({
                                                 .align = "center",
                                                 .text  = "[-20..220]",
                                                 .y     = 10 * px,
                                               })
                                             )
);

}  // namespace

void widgets::arc_value_range(crui::obj screen) { crui::place<ui>(screen); }
