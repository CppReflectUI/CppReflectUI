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

#include <string_view>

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

// The reads of LVGL that a swipe of the run takes, each a quarter of Signal's target on: 72 px in
// all, past the 50 px from which LVGL calls a drag a swipe.
constexpr int swipe_reads    = 6;
constexpr int reads_a_target = 4;

// A swipe from the middle of the face, to the side by `across_by` and down by `down_by` of a read.
void drag(
  crui::application& app, crui::pointer<>& finger, int across_by, int down_by, int after = settled
) {
  const crui::point from{across / 2, across / 2};
  const int read = sig.size.target->raw() / reads_a_target;
  finger.press(from);
  steps(app, 1);
  for (int i = 1; i <= swipe_reads; ++i) {
    finger.move({from.x + across_by * i * read, from.y + down_by * i * read});
    steps(app, 1);
  }
  finger.release();
  steps(app, after);
}

// A swipe to the side, left when `way` is negative.
void swipe(crui::application& app, crui::pointer<>& finger, int way) { drag(app, finger, way, 0); }

// A swipe down: the way out of a screen that was opened from the applications.
void swipe_down(crui::application& app, crui::pointer<>& finger) { drag(app, finger, 0, 1); }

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

// The four tiles of the applications stand as the four switches do: around the middle of the face
// with space-3 between them.
constexpr crui::point map_tile{across / 2 - to_a_tile, across / 2 - to_a_tile};
constexpr crui::point route_tile{across / 2 + to_a_tile, across / 2 - to_a_tile};
constexpr crui::point inbox_tile{across / 2 - to_a_tile, across / 2 + to_a_tile};
constexpr crui::point music_tile{across / 2 + to_a_tile, across / 2 + to_a_tile};

// A tap on a tile of the applications opens `to` and its picture is written; false if not.
bool opens(crui::application& app, crui::pointer<>& finger, crui::point tile, screen to) {
  tap(app, finger, tile);
  return current.get() == to;
}

// A swipe to the left of the volume shows the applications. The map opens the navigation, where a
// swipe to the side changes nothing and one down leads back.
int open_the_navigation(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  swipe(app, finger, -1);
  if (current.get() != screen::applications) return 21;
  if (!crui::write_png(screen, "watch_applications.png")) return 3;
  if (!opens(app, finger, map_tile, screen::navigation)) return 22;
  if (!crui::write_png(screen, "watch_navigation.png")) return 3;
  swipe(app, finger, -1);
  if (current.get() != screen::navigation) return 23;
  swipe_down(app, finger);
  return current.get() == screen::applications ? 0 : 24;
}

// The grid of the route's choices stands below its heading, so its upper row reaches from above
// half a tile over the middle of the face down to just above the middle, and the wide tile below
// it covers the point as far under the middle.
constexpr crui::point tolls{across / 2 + to_a_tile, across / 2 - to_a_tile / 2};
constexpr crui::point end_route{across / 2, across / 2 + to_a_tile};

// Tolls are avoided at first. A tap on the tile allows them, and END ROUTE leaves the screen.
int choose_the_route(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  if (!opens(app, finger, route_tile, screen::map_options)) return 25;
  if (!crui::write_png(screen, "watch_map_options.png")) return 3;
  if (!tolls_are_avoided()) return 26;
  tap(app, finger, tolls);
  if (tolls_are_avoided()) return 27;
  tap(app, finger, end_route);
  return current.get() == screen::applications ? 0 : 28;
}

// The two answers of a message stand where the two buttons of the volume do. DISMISS puts the
// message away.
int answer_the_message(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  if (!opens(app, finger, inbox_tile, screen::notification)) return 29;
  if (!crui::write_png(screen, "watch_notification.png")) return 3;
  tap(app, finger, quieter);
  return current.get() == screen::applications ? 0 : 30;
}

// The player's one button is the lowest of its column, in the middle. A step of the bezel is the
// next track and one back the first again; a tap pauses; a swipe down leaves.
int play_the_music(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  using namespace std::string_view_literals;
  if (!opens(app, finger, music_tile, screen::media)) return 31;
  if (!crui::write_png(screen, "watch_media.png")) return 3;
  knob.turn(crui::counter{1});
  steps(app, 2);
  if (track_title() != "PAPER BOATS"sv) return 32;
  knob.turn(crui::counter{-1});
  steps(app, 2);
  if (track_title() != "NIGHT DRIVE"sv || !music_plays()) return 33;
  tap(app, finger, {across / 2, button_row});
  if (music_plays()) return 34;
  swipe_down(app, finger);
  return current.get() == screen::applications ? 0 : 35;
}

// Three swipes to the right show the face again, and one more changes nothing: it is the first.
// The applications leave to the right as the volume comes back, not upward as they do when an
// application opens: the picture is taken while both are on the face.
int swipe_back(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  drag(app, finger, 1, 0, sliding);
  if (current.get() != screen::volume) return 36;
  if (!crui::write_png(screen, "watch_back.png")) return 3;
  steps(app, settled);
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
  if (const int wrong = watch::open_the_navigation(app, finger, display.screen())) return wrong;
  if (const int wrong = watch::choose_the_route(app, finger, display.screen())) return wrong;
  if (const int wrong = watch::answer_the_message(app, finger, display.screen())) return wrong;
  if (const int wrong = watch::play_the_music(app, knob, finger, display.screen())) return wrong;
  return watch::swipe_back(app, finger, display.screen());
}
