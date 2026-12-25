#include "widgets.hpp"

namespace {

using namespace widgets;

// Whether the switch is on, and what the label says about it.
// The C example reads the switch in an event handler and writes the label there.
// One difference: built a second time, the C example starts switched off; here the
// switch shows the state as it is.
constinit crui::state<bool> on{false};
constinit crui::state<const char*> status{"State: OFF"};

constexpr auto ui = crui::group(
  {
    .flex_flow = "column",
    .style     = {.flex_cross_place = "center", .pad_row = tok.gap.md},
  },
  crui::toggle({.checked = crui::bind(on), .style = original_sizes}),  // follows, and writes back
  crui::label({.text = crui::bind(status)})
);

}  // namespace

void widgets::switch_event(crui::obj screen) {
  // Once, however often the example is built: the text follows the switch from now on.
  static const auto following =
    on.observe([](bool now) { status = now ? "State: ON" : "State: OFF"; });
  if (following == nullptr) return;  // LVGL had no memory for the observer
  crui::place<ui>(screen);
}
