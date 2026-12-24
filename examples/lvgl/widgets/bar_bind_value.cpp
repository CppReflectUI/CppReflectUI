#include "widgets.hpp"

#include <mp-units/systems/si.h>

namespace {

using namespace widgets;
using namespace crui::units;
using mp_units::percent;

// The value of the bar and of the label between the two buttons.
constinit crui::state level{50 * percent};

// One step down or up. Past either end the value starts again from the other.
// The C example gives these rules to LVGL's increment event; here they are code.
void step_down() {
  level.update([](auto v) {
    v -= 5 * percent;
    return v < 0 * percent ? 100 * percent : v;
  });
}

void step_up() {
  level.update([](auto v) {
    v += 5 * percent;
    return v > 100 * percent ? 0 * percent : v;
  });
}

// The row of the two buttons: a box without its own look.
constexpr auto stepper = crui::style({
  .bg_opa           = tok.opacity.none,
  .border_width     = tok.bar.stepper.border_width,
  .flex_cross_place = "center",
  .flex_main_place  = "space_between",
  .pad_column       = tok.bar.stepper.gap,
});

constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::bar({.size = {90 * pct, 20 * px}, .value = crui::bind(level)}),
  crui::row(
    {.size = {180 * px, crui::size_content}, .style = stepper},
    // A click steps once; holding the button down repeats the step.
    crui::button(
      {.style = original_sizes, .on_clicked = &step_down, .on_long_pressed_repeat = &step_down},
      crui::label({.align = "center", .text = "-"})
    ),
    crui::label({.text = crui::bind(level, "{}%")}),
    crui::button(
      {.style = original_sizes, .on_clicked = &step_up, .on_long_pressed_repeat = &step_up},
      crui::label({.align = "center", .text = "+"})
    )
  )
);

}  // namespace

void widgets::bar_bind_value(crui::obj screen) { crui::place<ui>(screen); }
