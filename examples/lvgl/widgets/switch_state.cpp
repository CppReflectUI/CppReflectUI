#include "widgets.hpp"

namespace {

using namespace widgets;

// Off, on, and the same two again as switches that cannot be used.
constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})}, crui::toggle(),
  crui::toggle({.checked = true}), crui::toggle({.disabled = true}),
  crui::toggle({.checked = true, .disabled = true})
);

}  // namespace

void widgets::switch_state(crui::obj screen) { crui::place<ui>(screen); }
