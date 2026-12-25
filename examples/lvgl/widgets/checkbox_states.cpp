#include "widgets.hpp"

namespace {

using namespace widgets;

// Unticked, ticked, and the same two again as boxes that cannot be used.
constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::checkbox({.text = "Unchecked", .style = original_sizes}),
  crui::checkbox({.checked = true, .text = "Checked", .style = original_sizes}),
  crui::checkbox({.disabled = true, .text = "Disabled", .style = original_sizes}),
  crui::checkbox({
    .checked  = true,
    .disabled = true,
    .text     = "Disabled + Checked",
    .style    = original_sizes,
  })
);

}  // namespace

void widgets::checkbox_states(crui::obj screen) { crui::place<ui>(screen); }
