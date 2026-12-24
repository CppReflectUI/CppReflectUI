// A program that each settings file in presets/ builds: it uses none of what they forbid.
#include <crui/crui.hpp>

constinit crui::state taps{crui::counter{}};
void tapped() { ++taps; }

constexpr auto ui = crui::column(
  crui::label({.text = crui::bind(taps, "{} taps")}),
  crui::button(
    {.size = {96 * crui::px, 48 * crui::px}, .on_clicked = &tapped},
    crui::label({.align = "center", .text = "Tap"})
  )
);

constinit crui::frame<320, 240> frame;  // the display's memory

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  ++taps;
  return taps.get().value == 1 ? 0 : 2;
}
