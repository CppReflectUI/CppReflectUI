#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// What the arc reports as its value.
struct arc_value {
  std::int32_t value;
};

// The label follows this; the arc's event handler writes it.
// The C example writes the label's text in its handler instead.
constinit crui::state<arc_value> reading{};

void show_value(crui::event e) {
  reading = arc_value{e.target<crui::view<"arc">>().get<"value">()};
}

constexpr auto ui = crui::group(
  {
    .flex_flow = "column",
    .style     = {.flex_cross_place = "center", .pad_row = tok.gap.md},
  },
  crui::arc({
    .id               = "dial",
    .size             = {150 * px, 150 * px},
    .on_value_changed = &show_value,
  }),
  crui::label({.text = crui::bind(reading, "Value: {}")})
);

}  // namespace

void widgets::arc_event(crui::obj screen) {
  auto built = crui::mount<ui>(screen);
  if (!built) return;
  // An arc has no value until one is set, and LVGL reports that as -32768. The C
  // example shows this number at the start, so the label starts from the arc too.
  reading = arc_value{built->get<"dial">().get<"value">()};
  built->detach();
}
