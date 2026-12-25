#include "widgets.hpp"

#include <mp-units/systems/si.h>

namespace {

using namespace widgets;
using namespace crui::units;

// One value for the slider and the label: drag the slider and the label follows.
constinit crui::state level{50 * mp_units::percent};

constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::slider({.value = crui::bind(level), .width = 90 * pct, .style = original_sizes}),
  crui::label({.text = crui::bind(level, "Value: {}/100")})
);

}  // namespace

void widgets::slider_bind_value(crui::obj screen) { crui::place<ui>(screen); }
