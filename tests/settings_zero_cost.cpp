// A restriction changes no code: this file is compiled with no restriction and with all of them
// (tests/settings/all_forbidden.hpp included first), and the two objects must have the same
// code and the same symbols. It uses none of what the restrictions forbid.
#include <crui/crui.hpp>

namespace {

constinit crui::state taps{crui::counter{}};

void tap() { ++taps; }

constexpr auto ui = crui::column[
    crui::label({.id = "count", .text = crui::bind(taps, "{} taps")}),
    crui::button({.ext_click_area = 24, .on_clicked = &tap})[crui::label({.text = "Tap"})]];

}  // namespace

int build(crui::obj parent) {
  auto root = crui::mount<ui>(parent);
  return root.has_value() ? 0 : 1;
}
