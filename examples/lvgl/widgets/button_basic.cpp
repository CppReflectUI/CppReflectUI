#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// A button as large as its label needs, and one with a size of its own.
constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::button({.style = original_sizes}, crui::label({.align = "center", .text = "Click me"})),
  crui::button(
    {.size = {160 * px, 48 * px}}, crui::label({.align = "center", .text = "Wide button"})
  )
);

}  // namespace

void widgets::button_basic(crui::obj screen) { crui::place<ui>(screen); }
