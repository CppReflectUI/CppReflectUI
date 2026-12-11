// The watch of design/watch: a face, quick settings and a volume ring on a round display of
// 466 px, turned by a bezel.
//
//   watch    checks the three screens with a knob and a finger, and writes watch_face.png,
//            watch_quick_settings.png and watch_volume.png
//
// main.cpp starts the application and draws the watch without a window. platform/window.cpp is the
// same watch in a window, with the mouse wheel as the bezel.

#include "design/design.hpp"
#include "screens/pages.hpp"
#include "shell.hpp"
#include "state.hpp"

#include <crui/crui.hpp>
#include <crui/encoder.hpp>
#include <crui/png.hpp>
#include <crui/pointer.hpp>
#include <crui/signal.hpp>

namespace {

constinit crui::frame<watch::across, watch::across> frame;

}  // namespace

namespace watch {

// Moves the clock on by 10 ms and draws, `count` times.
void steps(crui::application& app, int count) {
  for (int i = 0; i < count; ++i) app.advance(10 * crui::ms), app.step();
}

// Past a slide of a page, and past the theme's transition of a button.
constexpr int settled = 40;

// Into a slide of a page: the page that comes in is built, and the one that leaves still stands.
constexpr int sliding = 5;

//! [checks]
// A tap: the finger goes down at `at`, and lifts at the next read.
void tap(crui::application& app, crui::pointer<>& finger, crui::point at) {
  finger.press(at);
  steps(app, 1);
  finger.release();
  steps(app, settled);
}

// The middle of the torch's tile, from the tokens: the four tiles stand around the middle of the
// face with space-3 between them, and the torch is the one below on the left.
constexpr int to_a_tile = (sig.space._3->raw() + tok.size.target->raw()) / 2;
constexpr crui::point torch_tile{across / 2 - to_a_tile, across / 2 + to_a_tile};

// A swipe from the middle of the face: a quarter of Signal's target in each of six reads of LVGL
// (72 px in all, past LVGL's 50 px), left when `way` is negative.
void swipe(crui::application& app, crui::pointer<>& finger, int way) {
  const crui::point from{across / 2, across / 2};
  finger.press(from);
  steps(app, 1);
  for (int i = 1; i <= 6; ++i) {
    finger.move({from.x + way * i * sig.size.target->raw() / 4, from.y});
    steps(app, 1);
  }
  finger.release();
  steps(app, settled);
}

// One step of the bezel on the face shows the quick settings. A second step while they slide in
// already moves the focus there, since the face that leaves takes no turn. With one more the
// focus is on the third switch, the torch, and a press switches it on. A tap where the tokens put
// the torch's tile switches it too.
int turn_to_the_torch(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  if (!crui::write_png(screen, "watch_face.png")) return 3;
  knob.turn(crui::counter{1});
  steps(app, sliding);
  knob.turn(crui::counter{1});
  steps(app, settled);
  if (current.get() != screen::quick_settings) return 4;
  if (torch_is_on()) return 5;
  knob.turn(crui::counter{1});
  steps(app, 2);
  knob.press();
  steps(app, 2);
  knob.release();
  steps(app, settled);
  if (!torch_is_on()) return 6;
  if (current.get() != screen::quick_settings) return 7;
  if (!crui::write_png(screen, "watch_quick_settings.png")) return 3;
  // A finger switches the same tile: off, and on again.
  tap(app, finger, torch_tile);
  if (torch_is_on()) return 15;
  tap(app, finger, torch_tile);
  return torch_is_on() ? 0 : 16;
}

// A swipe to the left shows the volume. Two steps of the bezel make it 10 % louder, one back 5 %
// quieter, and a turn far past the end stops at the loudest.
int turn_the_volume(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  swipe(app, finger, -1);
  if (current.get() != screen::volume) return 8;
  knob.turn(crui::counter{2});
  steps(app, 2);
  if (volume.get().value != 50) return 9;
  knob.turn(crui::counter{-1});
  steps(app, 2);
  if (volume.get().value != 45) return 10;
  if (!crui::write_png(screen, "watch_volume.png")) return 3;
  knob.turn(crui::counter{40});
  steps(app, 2);
  return volume.get().value == loudest.value ? 0 : 11;
}

// The middles of the two buttons of the volume, from the tokens. They stand side by side around
// the middle of the face with space-6 between them. Their row is the lowest of a column that is
// centred on the face and no taller than the text area, so the point half a target below the
// middle of the face lies in it.
constexpr int to_a_button = (sig.space._6->raw() + tok.size.target->raw()) / 2;
constexpr int button_row  = across / 2 + tok.size.target->raw() / 2;
constexpr crui::point quieter{across / 2 - to_a_button, button_row};
constexpr crui::point louder{across / 2 + to_a_button, button_row};

// The volume is at its loudest. A tap on the plus leaves it there and one on the minus takes one
// step off; at silence a tap on the minus leaves it there and one on the plus adds one step.
int tap_the_volume(crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger) {
  tap(app, finger, louder);
  if (volume.get().value != loudest.value) return 17;
  tap(app, finger, quieter);
  if (volume.get().value != loudest.value - volume_step.value) return 18;
  knob.turn(crui::counter{-40});
  steps(app, 2);
  tap(app, finger, quieter);
  if (volume.get().value != 0) return 19;
  tap(app, finger, louder);
  return volume.get().value == volume_step.value ? 0 : 20;
}

// Two swipes to the right show the face again, and one more changes nothing: it is the first.
int swipe_back(crui::application& app, crui::pointer<>& finger) {
  swipe(app, finger, 1);
  if (current.get() != screen::quick_settings) return 12;
  swipe(app, finger, 1);
  if (current.get() != screen::face) return 13;
  swipe(app, finger, 1);
  return current.get() == screen::face ? 0 : 14;
}
//! [checks]

}  // namespace watch

int main() {
  crui::application app;
  crui::display display{app, frame, crui::signal::dark};
  crui::encoder knob{display};  // before the widgets: they join its focus order as they are made
  crui::pointer finger{display};
  if (!watch::start(display.screen())) return 1;
  watch::steps(app, 5);  // past the first refresh
  if (display.screen().get<"width">() != watch::across) return 2;

  if (const int wrong = watch::turn_to_the_torch(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::turn_the_volume(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::tap_the_volume(app, knob, finger)) return wrong;
  return watch::swipe_back(app, finger);
}
