#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// A button as it is, one that stays checked, and one that cannot be used.
constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::button(
    {.size = {160 * px, 40 * px}, .style = original_sizes},
    crui::label({.align = "center", .text = "Normal"})
  ),
  crui::button(
    {
      .checkable = true,
      .checked   = true,
      .size      = {160 * px, 40 * px},
      .style     = original_sizes,
    },
    crui::label({.align = "center", .text = "Checked"})
  ),
  crui::button(
    {.disabled = true, .size = {160 * px, 40 * px}, .style = original_sizes},
    crui::label({.align = "center", .text = "Disabled"})
  )
);

}  // namespace

void widgets::button_states(crui::obj screen) { crui::place<ui>(screen); }
