// Step 6 of the coffee machine tutorial (docs/tutorial.md): the program of
// step 5, split into files: the state, the parts, a file for each screen, the design, and the shell
// that shows the pages. Nothing else changes, and the pictures are the ones of step 5.
//
//   coffee_6    checks the screens as step 5 does, then writes coffee_6.png (the drinks),
//               coffee_6_cup.png (the cup) and coffee_6_enjoy.png (the finished cup)
//
// main.cpp starts the application and draws the machine without a window, as the steps before it
// do. platform/window.cpp is the same machine in a window.

#include "design/design.hpp"
#include "screens/brewing.hpp"
#include "shell.hpp"
#include "state.hpp"

#include <crui/crui.hpp>
#include <crui/png.hpp>
#include <crui/pointer.hpp>

#include <mp-units/systems/si.h>

namespace {

constinit crui::frame<coffee::width, coffee::height> frame;

}  // namespace

namespace coffee {

using namespace crui::units;
using namespace mp_units::si::unit_symbols;

// Moves the clock on by 10 ms and draws, `count` times.
void steps(crui::application& app, int count) {
  for (int i = 0; i < count; ++i) app.advance(10 * crui::ms), app.step();
}

//! [checks]
// Where the tokens put the middle of the ring: the left margin plus half the ring, and the middle
// of the content between the header and the gap above the footer.
constexpr crui::point ring_middle{
  tok.layout.margin->raw() + tok.size.ring->raw() / 2,
  tok.layout.header_height->raw() +
    (tok.size.screen_height->raw() - tok.layout.header_height->raw() -
     tok.layout.footer_height->raw() - tok.layout.gap->raw()) /
      2,
};

// The screens of the mock-up that show icons: the drinks with the espresso chosen, and its cup at
// strength 4 of 5 and 40 mL, once the page has slid in.
int picture_the_icons(crui::application& app, crui::obj screen) {
  if (!crui::write_png(screen, "coffee_6.png")) return 3;
  bold = strength{4};
  go<screen::your_cup>();
  steps(app, 30);
  if (!crui::write_png(screen, "coffee_6_cup.png")) return 3;
  go<screen::drinks>();
  steps(app, 30);
  return 0;
}

// The mock-up's cup brews: a cappuccino, Medium, 180 mL, until 20 of its 45 seconds are left. The
// ring is then 55 percent full, and the machine is extracting.
int brew_like_the_mock_up(crui::application& app) {
  chosen = drink::cappuccino, cup = sizes_of(drink::cappuccino).usual, bold = strength{3};
  go<screen::brewing>();
  for (int i = 0; i < 3000 && left.get() != 20 * s; ++i) steps(app, 1);
  if (left.get() != 20 * s) return 2;
  return extracting() ? 0 : 2;
}

// A finger lifted before the second does not cancel; one that stays a second does.
int hold_the_ring(crui::application& app, crui::pointer<>& finger) {
  finger.press(ring_middle);
  steps(app, 40);
  finger.release();
  steps(app, 10);
  if (current.get() != screen::brewing) return 9;
  finger.press(ring_middle);
  steps(app, 120);
  finger.release();
  steps(app, 10);
  return current.get() == screen::your_cup ? 0 : 10;
}

// A swipe: the finger goes down at `from`, moves sideways a quarter of a target in each of six
// reads of LVGL (one and a half targets, past LVGL's 50 px), left when `way` is negative, and lifts.
constexpr int swipe_reads = 6;
constexpr int swipe_step  = sig.size.target->raw() / 4;

void swipe(crui::application& app, crui::pointer<>& finger, crui::point from, int way) {
  finger.press(from);
  steps(app, 1);
  for (int i = 1; i <= swipe_reads; ++i) {
    finger.move({from.x + way * i, from.y});
    steps(app, 1);
  }
  finger.release();
  steps(app, 1);
}

constexpr crui::point header_middle{width / 2, tok.layout.header_height->raw() / 2};

// A swipe either way leaves the brewing where it is.
int swipe_while_brewing(crui::application& app, crui::pointer<>& finger) {
  swipe(app, finger, header_middle, swipe_step);
  swipe(app, finger, header_middle, -swipe_step);
  steps(app, 30);
  return current.get() == screen::brewing ? 0 : 13;
}

// From the cup, a swipe right goes back to the drinks, a swipe left on to the cup, and one more on
// to the brewing.
int swipe_back_and_on(crui::application& app, crui::pointer<>& finger) {
  steps(app, 30);  // past the slide back to the cup
  swipe(app, finger, header_middle, swipe_step);
  steps(app, 30);
  if (current.get() != screen::drinks) return 14;
  swipe(app, finger, header_middle, -swipe_step);
  steps(app, 30);
  if (current.get() != screen::your_cup) return 14;
  swipe(app, finger, header_middle, -swipe_step);
  return current.get() == screen::brewing ? 0 : 14;
}

// Brewed to the end, the cup is ready; ten seconds later the machine shows the drinks again.
int brew_to_the_end(crui::application& app) {
  for (int i = 0; i < 5000 && current.get() != screen::enjoy; ++i) steps(app, 1);
  return current.get() == screen::enjoy ? 0 : 11;
}
}  // namespace coffee

int main() {
  crui::application app;
  crui::display display{app, frame};
  if (!coffee::start(display.screen())) return 1;
  crui::pointer finger{display};
  coffee::steps(app, 5);  // past the first refresh
  if (display.screen().get<"width">() != coffee::width) return 8;

  if (const int wrong = coffee::picture_the_icons(app, display.screen())) return wrong;
  if (const int wrong = coffee::brew_like_the_mock_up(app)) return wrong;
  if (const int wrong = coffee::swipe_while_brewing(app, finger)) return wrong;
  if (const int wrong = coffee::hold_the_ring(app, finger)) return wrong;
  if (const int wrong = coffee::swipe_back_and_on(app, finger)) return wrong;
  if (const int wrong = coffee::brew_to_the_end(app)) return wrong;

  // The cup has landed and the name is in place: the picture of the finished cup.
  coffee::steps(app, 100);
  if (!crui::write_png(display.screen(), "coffee_6_enjoy.png")) return 3;
  coffee::steps(app, 1000);
  return coffee::current.get() == coffee::screen::drinks ? 0 : 12;
}
