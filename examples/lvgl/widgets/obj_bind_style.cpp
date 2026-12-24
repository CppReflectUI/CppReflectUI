#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// Whether the panel has its dark look. The button flips it.
constinit crui::state<bool> dark{false};

void flip_theme() {
  dark.update([](bool now) { return !now; });
}

// One difference from the C example: that one adds a style to the panel while the
// flag is set (lv_obj_bind_style). A style cannot follow a state here. Instead the
// panel's checked state follows the flag, and the dark look is its style for that
// state. The picture is the same; the panel is also "checked" for anyone who asks.
constexpr auto dark_look = crui::style({
  .bg_color     = tok.panel.dark.fill,
  .border_color = tok.panel.dark.border,
  .text_color   = tok.panel.dark.text,
});

constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.lg})},
  crui::box(
    {
      .checked = crui::bind(dark),
      .size    = {240 * px, 120 * px},
      .style = {
        .border_width = tok.panel.border_width,
        .pad_all      = tok.panel.pad,
        .radius       = tok.panel.radius,
      },
      .style_checked = dark_look,
    },
    crui::label({.align = "center", .text = "Panel content"})
  ),
  crui::button(
    {.style = original_sizes, .on_clicked = &flip_theme},
    crui::label({.align = "center", .text = "Toggle theme"})
  )
);

}  // namespace

void widgets::obj_bind_style(crui::obj screen) { crui::place<ui>(screen); }
