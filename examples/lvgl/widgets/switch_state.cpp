#include "widgets.hpp"

namespace {

using namespace widgets;

// Off, on, and the same two again as switches that cannot be used.
constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::toggle({.style = original_sizes}), crui::toggle({.checked = true, .style = original_sizes}),
  crui::toggle({.disabled = true, .style = original_sizes}),
  crui::toggle({.checked = true, .disabled = true, .style = original_sizes})
);

}  // namespace

void widgets::switch_state(crui::obj screen) { crui::place<ui>(screen); }
