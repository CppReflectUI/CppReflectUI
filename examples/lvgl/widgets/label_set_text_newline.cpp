#include "widgets.hpp"

namespace {

using namespace widgets;

// A label with newline characters in its text, and a plain one to compare.
constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::label({.text = "First line\nSecond line\n\nFourth line"}),
  crui::label({.text = "Just a normal single line text."})
);

}  // namespace

void widgets::label_set_text_newline(crui::obj screen) { crui::place<ui>(screen); }
