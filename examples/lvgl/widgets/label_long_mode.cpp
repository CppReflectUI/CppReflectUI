#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// What every sample has: a filled, rounded background. Each adds its own color.
constexpr auto sample =
  crui::style({.bg_opa = tok.opacity.opaque, .radius = tok.label.sample.radius});

// One label per way of handling a text that is too long for it.
constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.md})},
  crui::label({
    .long_mode = "wrap",
    .text      = "Wrap keeps all text visible by splitting long lines into multiple rows.",
    .width     = 170 * px,
    .style     = sample | crui::style({.bg_color = tok.label.sample.wrap}),
  }),
  crui::label({
    .long_mode = "dots",
    .size      = {170 * px, 32 * px},
    .text      = "Dots shortens overflowing text and replaces the tail with '...'",
    .style     = sample | crui::style({.bg_color = tok.label.sample.dots}),
  }),
  crui::label({
    .long_mode = "scroll",
    .text      = "Scroll moves overflowing text back and forth inside the label area.",
    .width     = 170 * px,
    .style     = sample | crui::style({.bg_color = tok.label.sample.scroll}),
  }),
  crui::label({
    .long_mode = "scroll_circular",
    .text      = "Scroll circular continuously loops overflowing text forever.",
    .width     = 170 * px,
    .style     = sample | crui::style({.bg_color = tok.label.sample.circular}),
  }),
  crui::label({
    .long_mode = "clip",
    .text      = "Clip simply cuts any part that falls outside the label width.",
    .width     = 170 * px,
    .style     = sample | crui::style({.bg_color = tok.label.sample.clip}),
  })
);

}  // namespace

void widgets::label_long_mode(crui::obj screen) { crui::place<ui>(screen); }
