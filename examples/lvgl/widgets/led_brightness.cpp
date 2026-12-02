#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// The same LED dim, half lit and fully lit. Brightness goes from 0 to 255.
constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::widget<"led">({
    .brightness = 60,
    .color      = tok.led.orange,
    .size       = {40 * px, 40 * px},
  }),
  crui::widget<"led">({
    .brightness = 150,
    .color      = tok.led.orange,
    .size       = {40 * px, 40 * px},
  }),
  crui::widget<"led">({
    .brightness = 255,
    .color      = tok.led.orange,
    .size       = {40 * px, 40 * px},
  })
);

}  // namespace

void widgets::led_brightness(crui::obj screen) { crui::place<ui>(screen); }
