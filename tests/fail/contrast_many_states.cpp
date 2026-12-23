// A widget whose styles name more states than the check goes through.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::label({
  .text = "Save",
  .style_alt = {.text_opa = crui::raw(90 * crui::pct)},
  .style_checked = {.text_opa = crui::raw(91 * crui::pct)},
  .style_edited = {.text_opa = crui::raw(92 * crui::pct)},
  .style_focus_key = {.text_opa = crui::raw(93 * crui::pct)},
  .style_focused = {.text_opa = crui::raw(94 * crui::pct)},
  .style_hovered = {.text_opa = crui::raw(95 * crui::pct)},
  .style_pressed = {.text_opa = crui::raw(96 * crui::pct)},
  .style_scrolled = {.text_opa = crui::raw(97 * crui::pct)},
});

void build(crui::obj screen) { crui::place<ui>(screen); }
