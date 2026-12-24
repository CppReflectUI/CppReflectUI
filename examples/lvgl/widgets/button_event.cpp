#include "widgets.hpp"

namespace {

using namespace widgets;

//! [clicks]
// How often the button was clicked. The label below it follows.
// The C example writes the label's text in its event handler. One difference: built
// a second time, the C example starts at "Clicks: 0" again while its count goes on;
// here the label always shows the count.
constinit crui::state clicks{crui::counter{}};

void count_click() { ++clicks; }

constexpr auto ui = crui::group(
  {
    .flex_flow = "column",
    .style     = {.flex_cross_place = "center", .pad_row = tok.gap.md},
  },
  crui::button(
    {.style = original_sizes, .on_clicked = &count_click},
    crui::label({.align = "center", .text = "Click me"})
  ),
  crui::label({.text = crui::bind(clicks, "Clicks: {}")})
);
//! [clicks]

}  // namespace

void widgets::button_event(crui::obj screen) { crui::place<ui>(screen); }
