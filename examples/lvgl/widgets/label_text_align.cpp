#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// A thin frame shows how wide each label is.
constexpr auto framed = crui::style({.border_width = tok.label.frame_width});

// The same two lines, aligned left, in the middle and right.
constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::label({
    .text  = "Left aligned\nSecond line",
    .width = 220 * px,
    .style = framed | crui::style({.text_align = "left"}),
  }),
  crui::label({
    .text  = "Centered\nSecond line",
    .width = 220 * px,
    .style = framed | crui::style({.text_align = "center"}),
  }),
  crui::label({
    .text  = "Right aligned\nSecond line",
    .width = 220 * px,
    .style = framed | crui::style({.text_align = "right"}),
  })
);

}  // namespace

void widgets::label_text_align(crui::obj screen) { crui::place<ui>(screen); }
