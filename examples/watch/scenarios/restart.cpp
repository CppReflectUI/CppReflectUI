// RESTART in the quick settings: it asks for a restart once, and only for a finger that stays on it.

#include "scenarios.hpp"

#include "../messages.hpp"

namespace watch::scenarios {

namespace {

constexpr crui::duration hold_time = *tok.duration.restart_hold;
constexpr crui::duration half_held{hold_time.ms / 2};

// From the first tile of the quick settings to RESTART, the last.
constexpr int first_to_restart = 7;

int asked() { return restarts_asked.get().value; }

bool in_the_quick_settings() { return nav.current() == screen::quick_settings; }

crui::task<> open_the_quick_settings(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Pull the quick settings down");
  co_await pull_down(on);
  s.expect("RESTART is among the tiles", shows(on, "RESTART"));
}

// The middle of the word of the tile: a finger there is on the tile.
crui::point on_restart(stage on) {
  const crui::obj word = crui::widget_with_text(on.display, "RESTART");
  if (!word) return centre;
  const crui::area where = crui::track<2>{word}.first().where;
  return {where.x + where.width / 2, where.y + where.height / 2};
}

crui::task<> a_tap_does_nothing(crui::scenario& s, stage on) {
  co_await open_the_quick_settings(s, on);
  const picture before = picture_of(on);
  s.step("Tap RESTART");
  co_await tap(on, on_restart(on));
  s.expect("No restart is asked", asked() == 0);
  s.expect("The quick settings stay", in_the_quick_settings());
  s.expect("The screen is as it was", same(picture_of(on), before));
  s.done();
}

crui::task<> a_short_hold_does_nothing(crui::scenario& s, stage on) {
  co_await open_the_quick_settings(s, on);
  const picture before = picture_of(on);
  s.step("Rest a finger on RESTART for half the time");
  on.finger.press(on_restart(on));
  co_await crui::sleep(half_held);
  s.expect("The ring fills", differ(picture_of(on), before));
  s.step("Lift the finger, and wait past the time of a hold");
  on.finger.release();
  co_await crui::sleep(hold_time);
  s.expect("No restart is asked", asked() == 0);
  s.expect("The ring is gone", same(picture_of(on), before));
  s.done();
}

crui::task<> a_hold_asks_once(crui::scenario& s, stage on) {
  co_await open_the_quick_settings(s, on);
  s.step("Rest a finger on RESTART until the ring is full");
  on.finger.press(on_restart(on));
  co_await crui::sleep(hold_time);
  co_await crui::sleep(settled);
  s.expect("A restart is asked", asked() == 1);
  s.expect("The watch shows its face", nav.current() == screen::home && side.get() == beside::face);
  s.step("Leave the finger there twice as long, and lift it");
  co_await crui::sleep(hold_time);
  co_await crui::sleep(hold_time);
  on.finger.release();
  co_await crui::sleep(settled);
  s.expect("It was asked once", asked() == 1);
  s.expect("The face stays", nav.current() == screen::home && side.get() == beside::face);
  s.done();
}

crui::task<> a_message_ends_the_hold(crui::scenario& s, stage on) {
  co_await open_the_quick_settings(s, on);
  const picture before = picture_of(on);
  s.step("Rest a finger on RESTART, and let a message arrive");
  on.finger.press(on_restart(on));
  co_await crui::sleep(half_held);
  receive({message_id{77}, "EMAIL", "Lunch", "At noon?"}, true);
  co_await crui::sleep(hold_time);
  on.finger.release();
  co_await crui::sleep(settled);
  s.expect("No restart is asked", asked() == 0);
  s.step("Put the message away");
  put_message_away();
  co_await crui::sleep(settled);
  s.expect("The quick settings are back", in_the_quick_settings());
  s.expect("The ring is empty", same(picture_of(on), before));
  s.done();
}

crui::task<> the_bezel_holds_too(crui::scenario& s, stage on) {
  co_await open_the_quick_settings(s, on);
  s.step("Press the bezel: the focus comes to the first tile");
  co_await press_the_bezel(on);
  s.step("Turn the bezel to the last tile, and press it");
  co_await turn(on, first_to_restart);
  co_await press_the_bezel(on);
  s.expect("No restart is asked", asked() == 0);
  s.step("Keep the bezel pressed");
  on.knob.press();
  co_await crui::sleep(hold_time);
  co_await crui::sleep(settled);
  on.knob.release();
  co_await crui::sleep(settled);
  s.expect("A restart is asked, once", asked() == 1);
  s.done();
}

constexpr entry journeys[] = {
  {"restart_tap", "A tap on RESTART does nothing", &a_tap_does_nothing},
  {"restart_short_hold", "A short hold on RESTART does nothing", &a_short_hold_does_nothing},
  {"restart_hold", "A full hold on RESTART asks for a restart once", &a_hold_asks_once},
  {"restart_interrupted", "A message ends a hold on RESTART", &a_message_ends_the_hold},
  {"restart_bezel", "A held bezel asks for a restart too", &the_bezel_holds_too},
};

}  // namespace

std::span<const entry> restart_scenarios() { return journeys; }

}  // namespace watch::scenarios
