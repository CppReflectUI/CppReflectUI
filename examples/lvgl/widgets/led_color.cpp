#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// A red, a green and a blue LED.
constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::widget<"led">({.color = tok.led.red, .size = {40 * px, 40 * px}}),
  crui::widget<"led">({.color = tok.led.green, .size = {40 * px, 40 * px}}),
  crui::widget<"led">({.color = tok.led.blue, .size = {40 * px, 40 * px}})
);

}  // namespace

void widgets::led_color(crui::obj screen) { crui::place<ui>(screen); }
