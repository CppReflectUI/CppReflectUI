#include "get_started.hpp"

namespace {

using namespace crui::units;

// How often the button was clicked. The label follows it.
// One difference from the C example: that one shows "Button" until the first
// click, this one shows "Button: 0".
constinit crui::state clicks{crui::counter{}};

void count_click() { ++clicks; }

constexpr auto ui = crui::group(
  crui::button(
    {
      .pos        = {10 * px, 10 * px},
      .size       = {120 * px, 50 * px},
      .on_clicked = &count_click,
    },
    crui::label({.align = "center", .text = crui::bind(clicks, "Button: {}")})
  )
);

}  // namespace

void get_started::button(crui::obj screen) { crui::place<ui>(screen); }
