#include "widgets.hpp"

#include <mp-units/systems/si.h>

namespace {

using namespace widgets;
using namespace crui::units;

// One value for the arc, the label inside it and the slider: move the slider and
// the other two follow.
// The C example also limits its subject to 0..100. A state has no limits; the
// slider's own range keeps the value inside them here.
constinit crui::state level{50 * mp_units::percent};

constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  // The arc only shows the value: it takes no clicks and has no knob.
  crui::arc(
    {
      .clickable  = false,
      .size       = {160 * px, 160 * px},
      .value      = crui::bind(level),
      .style_knob = {.bg_opa = tok.opacity.none},
    },
    crui::label({.align = "center", .text = crui::bind(level)})
  ),  // "50 %"
  crui::slider({.value = crui::bind(level), .width = 220 * px, .style = original_sizes})
);

}  // namespace

void widgets::arc_bind_value(crui::obj screen) { crui::place<ui>(screen); }
