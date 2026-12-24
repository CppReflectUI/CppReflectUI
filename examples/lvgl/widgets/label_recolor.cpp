#include "widgets.hpp"

using namespace crui::units;

namespace {

// A label that reads the #rrggbb color commands in its text.
// The label is the whole tree and sits on the screen itself: the text is wider
// than the screen, and the scrollbar this gives must be the screen's own.
constexpr auto ui = crui::label({
  .align   = "center",
  .recolor = true,
  .text    = "Write a #ff0000 red# word, a #00a000 green# word, and a #0000ff blue# word.",
  .width   = 90 * pct,
  .style   = widgets::original_colors | crui::style({.text_align = "center"}),
});

}  // namespace

void widgets::label_recolor(crui::obj screen) { crui::place<ui>(screen); }
