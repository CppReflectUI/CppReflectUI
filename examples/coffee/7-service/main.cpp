// Step 7 of the coffee machine tutorial (docs/research/tutorial-coffee-draft.md): a service page in
// a file of its own, which comes down from the top, the program's settings in lvgl26.json, and a
// display that follows the mode: Signal's day or dark theme, and every look with a colour.
//
//   coffee_7    checks the screens as step 6 does, and the service page, then writes coffee_7.png
//               (the drinks), coffee_7_service.png and coffee_7_service_dark.png (the service page
//               by day and in the dark mode)
//
// main.cpp starts the application and draws the machine without a window, as the steps before it
// do. platform/window.cpp is the same machine in a window.

#include "design/design.hpp"
#include "screens/brewing.hpp"
#include "shell.hpp"
#include "state.hpp"

#include <lv/lv.hpp>
#include <lv/png.hpp>
#include <lv/pointer.hpp>
#include <lv/signal.hpp>

#include <mp-units/systems/si.h>

namespace {

constinit lv::frame<coffee::width, coffee::height> frame;

}  // namespace

namespace coffee {

using namespace lv::units;
using namespace mp_units::si::unit_symbols;

// Moves the clock on by 10 ms and draws, `count` times.
void steps(lv::application& app, int count) {
  for (int i = 0; i < count; ++i) app.advance(10 * lv::ms), app.step();
}

//! [checks]
// Where the tokens put the middle of the ring: the left margin plus half the ring, and the middle
// of the content between the header and the gap above the footer.
constexpr lv::point ring_middle{
  tok.layout.margin->raw() + tok.size.ring->raw() / 2,
  tok.layout.header_height->raw() +
    (tok.size.screen_height->raw() - tok.layout.header_height->raw() -
     tok.layout.footer_height->raw() - tok.layout.gap->raw()) /
      2,
};

// A tap: the finger goes down at `at`, and lifts at the next read.
void tap(lv::application& app, lv::pointer<>& finger, lv::point at) {
  finger.press(at);
  steps(app, 1);
  finger.release();
  steps(app, 1);
}

// Where the tokens put the middle of the gear, whose target reaches a gap into the right margin,
// and the middle of BACK, at the start of the footer.
constexpr lv::point gear_middle{
  width - tok.layout.margin->raw() + tok.layout.gap->raw() - tok.size.target->raw() / 2,
  tok.layout.header_height->raw() / 2
};
constexpr lv::point back_middle{
  tok.layout.margin->raw() + tok.size.target->raw() / 2,
  height - tok.layout.footer_height->raw() + tok.size.target->raw() / 2
};

// The gear opens the service page from the top: its picture by day, and in the dark mode. BACK
// closes it.
int open_the_service_page(lv::application& app, lv::pointer<>& finger, lv::obj screen) {
  if (!lv::write_png(screen, "coffee_7.png")) return 3;
  tap(app, finger, gear_middle);
  steps(app, 30);
  if (current.get() != screen::service) return 15;
  if (!lv::write_png(screen, "coffee_7_service.png")) return 3;
  mode = lv::signal::mode::dark;
  steps(app, 5);
  if (!lv::write_png(screen, "coffee_7_service_dark.png")) return 3;
  mode = lv::signal::mode::day;
  steps(app, 5);
  tap(app, finger, back_middle);
  steps(app, 30);
  return current.get() == screen::drinks ? 0 : 16;
}

// The mock-up's cup brews: a cappuccino, Medium, 180 mL, until 20 of its 45 seconds are left. The
// ring is then 55 percent full, and the machine is extracting.
int brew_like_the_mock_up(lv::application& app) {
  chosen = drink::cappuccino, cup = sizes_of(drink::cappuccino).usual, bold = strength{3};
  go<screen::brewing>();
  for (int i = 0; i < 3000 && left.get() != 20 * s; ++i) steps(app, 1);
  if (left.get() != 20 * s) return 2;
  return extracting() ? 0 : 2;
}

// A finger lifted before the second does not cancel; one that stays a second does.
int hold_the_ring(lv::application& app, lv::pointer<>& finger) {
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
constexpr int swipe_step  = tok.size.target->raw() / 4;

void swipe(lv::application& app, lv::pointer<>& finger, lv::point from, int way, int down = 0) {
  finger.press(from);
  steps(app, 1);
  for (int i = 1; i <= swipe_reads; ++i) {
    finger.move({from.x + way * i, from.y + down * i});
    steps(app, 1);
  }
  finger.release();
  steps(app, 1);
}

constexpr lv::point header_middle{width / 2, tok.layout.header_height->raw() / 2};

// A swipe either way leaves the brewing where it is.
int swipe_while_brewing(lv::application& app, lv::pointer<>& finger) {
  swipe(app, finger, header_middle, swipe_step);
  swipe(app, finger, header_middle, -swipe_step);
  steps(app, 30);
  return current.get() == screen::brewing ? 0 : 13;
}

// From the cup, a swipe right goes back to the drinks, a swipe left on to the cup, and one more on
// to the brewing.
int swipe_back_and_on(lv::application& app, lv::pointer<>& finger) {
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

// A swipe down on the drinks opens the service page, and a swipe right closes it.
int swipe_to_the_service_page(lv::application& app, lv::pointer<>& finger) {
  swipe(app, finger, header_middle, 0, swipe_step);
  steps(app, 30);
  if (current.get() != screen::service) return 17;
  swipe(app, finger, header_middle, swipe_step);
  steps(app, 30);
  return current.get() == screen::drinks ? 0 : 17;
}

// Brewed to the end, the cup is ready; ten seconds later the machine shows the drinks again.
int brew_to_the_end(lv::application& app) {
  for (int i = 0; i < 5000 && current.get() != screen::enjoy; ++i) steps(app, 1);
  return current.get() == screen::enjoy ? 0 : 11;
}
}  // namespace coffee

int main() {
  lv::application app;
  lv::display display{app, frame, lv::signal::day};
  display.follow(coffee::mode, {lv::signal::day, lv::signal::dark});
  if (!coffee::start(display.screen())) return 1;
  lv::pointer finger{display};
  coffee::steps(app, 5);  // past the first refresh
  if (display.screen().get<"width">() != coffee::width) return 8;

  if (const int wrong = coffee::open_the_service_page(app, finger, display.screen())) return wrong;
  if (const int wrong = coffee::swipe_to_the_service_page(app, finger)) return wrong;
  if (const int wrong = coffee::brew_like_the_mock_up(app)) return wrong;
  if (const int wrong = coffee::swipe_while_brewing(app, finger)) return wrong;
  if (const int wrong = coffee::hold_the_ring(app, finger)) return wrong;
  if (const int wrong = coffee::swipe_back_and_on(app, finger)) return wrong;
  if (const int wrong = coffee::brew_to_the_end(app)) return wrong;

  coffee::steps(app, 1100);
  return coffee::current.get() == coffee::screen::drinks ? 0 : 12;
}
