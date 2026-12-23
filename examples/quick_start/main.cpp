// The quick start of the documentation: docs/quick-start.md shows this file piece by piece.

#include <crui/all.hpp>
#include <crui/png.hpp>
#include <crui/signal.hpp>

#include <mp-units/systems/si.h>

using namespace crui::units;
using namespace mp_units::si::unit_symbols;

//! [readme]
//! [theme]
// The look of the program: the compiler checks with it that every text can be read.
template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark>;
//! [theme]

//! [state]
constinit crui::state speed{0 * km / h};

void reset() { speed = 0 * km / h; }
//! [state]

//! [tree]
constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {320 * px, 240 * px}},
  crui::label({.text = "Speed"}),
  crui::arc(
    {
      .range = {0, 240},
      .size  = {120 * px, 120 * px},
      .value = crui::bind(speed),
    },
    crui::label({.align = "center", .text = crui::bind(speed)})
  ),
  crui::button({.on_clicked = &reset}, crui::label({.text = "Reset"}))
);
//! [tree]
//! [readme]

//! [main]
constinit crui::frame<320, 240> frame;  // the display's memory

int main() {
  crui::application app;              // LVGL starts; it stops when app goes out of scope
  crui::display display{app, frame};  // no panel; its look is the declared one

  auto root = crui::mount<ui>(display.screen());  // creates the widgets, and owns them
  if (!root) return 1;

  speed = 120 * km / h;  // the dial and the text follow
  return crui::write_png(display.screen(), "quick_start.png") ? 0 : 2;
}
//! [main]
