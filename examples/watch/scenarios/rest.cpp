// The screen rests while nobody looks at the watch, and comes back when somebody does. The scenario says what
// the motion sensor of a watch would: the arm goes down, the watch lies still, the wrist turns up.

#include "scenarios.hpp"

#include "../messages.hpp"
#include "../screens/apps.hpp"
#include "../screens/pages.hpp"
#include "../screens/running.hpp"

namespace watch::scenarios {

namespace {

// What the platform sees.
void the_arm_goes_down() { rest.set_attention(crui::attention::away); }
void the_watch_lies_still() { rest.set_attention(crui::attention::still); }
void the_wrist_turns_up() { rest.set_attention(crui::attention::looked_at); }

bool lit() { return rest.level().get() == crui::screen_light::lit; }
bool dim() {
  return rest.level().get() == crui::screen_light::dim &&
         panel_light.get().value == light_of_level[0].value;
}
// Off: the panel makes no light, and nothing is drawn.
bool off(stage on) { return panel_light.get().value == 0 && !on.display.visible(); }

// Just past the time a dim screen takes to go off, and past the time a lowered arm leaves a touched one lit.
constexpr crui::duration a_moment     = 200 * ms;
constexpr crui::duration until_off    = {tok.duration.rest_off->ms + a_moment.ms};
constexpr crui::duration until_dim    = {tok.duration.rest_lit->ms + a_moment.ms};
constexpr crui::duration two_minutes  = 120'000 * ms;
constexpr crui::duration nearly_still = {tok.duration.rest_still->ms - settled.ms - a_moment.ms};

crui::task<> lower_the_arm(crui::scenario& s) {
  s.step("Lower the arm and wait until the screen is off");
  the_arm_goes_down();
  co_await crui::sleep(until_off);
}

crui::task<> the_arm_goes_down_and_up(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Open the weather");
  nav.go(screen::weather);
  co_await crui::sleep(settled);
  s.step("Lower the arm");
  the_arm_goes_down();
  s.expect("The screen is dim at once", dim());
  s.expect("It is still drawn", on.display.visible());
  s.expect("The wearer's brightness is as it was", kept.brightness.get() == brightest);
  s.step("Wait ten seconds");
  co_await crui::sleep(until_off);
  s.expect("The screen is off", off(on));
  s.step("Turn the wrist up");
  the_wrist_turns_up();
  s.expect("The screen is lit", lit() && on.display.visible());
  s.expect("It is as bright as before", panel_light.get().value == 100);
  s.expect("The weather is still open", nav.current() == screen::weather);
  s.step("Look at it for two minutes");
  co_await crui::sleep(two_minutes);
  s.expect("It stays lit", lit());
  s.done();
}

crui::task<> a_touch_only_wakes(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  co_await pull_down(on);
  co_await lower_the_arm(s);
  s.expect("The screen is off", off(on));
  s.step("Tap where LIGHT is");
  co_await tap_on(s, on, "LIGHT 3");
  s.expect("The screen is lit", lit());
  s.expect("The brightness did not change", kept.brightness.get() == brightest);
  s.step("Tap LIGHT again");
  co_await tap_on(s, on, "LIGHT 3");
  s.expect("Now it changed", shows(on, "LIGHT 1"));
  s.step("Leave the watch alone");
  co_await crui::sleep(until_dim);
  s.expect("The screen is dim again", dim());
  s.step("Swipe up from the bottom edge");
  co_await pull_up(on);
  s.expect("The swipe only lights the screen", lit() && nav.current() == screen::quick_settings);
  s.step("Swipe up once more");
  co_await pull_up(on);
  s.expect("The face is back", nav.current() == screen::home);
  the_wrist_turns_up();
  s.done();
}

crui::task<> the_bezel_only_wakes(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on, map);
  co_await lower_the_arm(s);
  s.step("Press the bezel");
  co_await press_the_bezel(on);
  s.expect("The screen is lit", lit());
  s.expect("No application opened", nav.current() == screen::applications);
  s.step("Go to the face, and lower the arm again");
  the_wrist_turns_up();
  show_the_face();
  co_await crui::sleep(settled);
  const crui::counter before = kept.volume.get();
  the_arm_goes_down();
  co_await crui::sleep(until_off);
  s.expect("The screen is off", off(on));
  s.step("Turn the bezel three steps");
  co_await turn(on, 3);
  s.expect("The screen is lit", lit());
  s.expect("The volume is as it was", kept.volume.get() == before);
  s.step("Turn it one step more");
  co_await turn(on, 1);
  s.expect("Now it is louder", kept.volume.get() > before);
  the_wrist_turns_up();
  s.done();
}

crui::task<> a_message_wakes(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  co_await lower_the_arm(s);
  s.expect("The screen is off", off(on));
  s.step("A mail arrives");
  receive({message_id{300}, "EMAIL", "Hello", "See you at ten."}, true);
  s.expect("The screen is lit", lit());
  co_await crui::sleep(settled);
  s.expect("The mail is on it", shows(on, "CLOSE"));
  s.step("Leave the watch alone");
  co_await crui::sleep(*tok.duration.rest_message);
  s.expect("The screen is dim again", dim());
  co_await crui::sleep(until_off);
  s.expect("Then it is off", off(on));
  s.step("Another mail arrives while POP-UPS is off");
  kept.popups = false;
  receive({message_id{301}, "EMAIL", "Later", "Read me when you like."}, true);
  s.expect("The screen stays off", off(on));
  the_wrist_turns_up();
  s.expect("The first mail is still open", nav.current() == screen::notification);
  s.done();
}

crui::task<> the_torch_stays_lit(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Light the torch and lower the arm");
  nav.go(screen::torch);
  co_await crui::sleep(settled);
  the_arm_goes_down();
  co_await crui::sleep(two_minutes);
  s.expect("It has all the light of the panel", torch_on.get() && panel_light.get().value == 100);
  s.step("Tap to put it out");
  co_await tap(on, centre);
  s.expect("It is out", !torch_on.get());
  co_await crui::sleep(until_dim);
  s.expect("The screen is dim", dim());
  the_wrist_turns_up();
  s.done();
}

crui::task<> each_level_of_the_setting(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Open the quick settings");
  co_await pull_down(on);
  s.expect("A new watch rests while the arm is down", shows(on, "RAISE"));
  s.step("Lay the watch down for two minutes");
  the_watch_lies_still();
  co_await crui::sleep(two_minutes);
  s.expect("It stays lit", lit());
  s.step("Tap RAISE");
  co_await tap_on(s, on, "RAISE");
  s.expect("It rests also while it lies still", shows(on, "+ STILL"));
  co_await crui::sleep(nearly_still);
  s.expect("Nearly a minute after the tap it is lit", lit());
  co_await crui::sleep(settled);
  s.expect("After a minute it is dim", dim());
  co_await crui::sleep(until_off);
  s.expect("Then it is off", off(on));
  s.step("Tap to light it, and tap + STILL");
  co_await tap(on, centre);
  co_await tap_on(s, on, "+ STILL");
  s.expect("It rests no more", shows(on, "REST OFF"));
  s.step("Lower the arm for two minutes");
  the_arm_goes_down();
  co_await crui::sleep(two_minutes);
  s.expect("It stays lit", lit());
  s.step("Tap REST OFF");
  co_await tap_on(s, on, "REST OFF");
  s.expect("It rests while the arm is down", shows(on, "RAISE"));
  co_await crui::sleep(until_dim);
  s.expect("The screen is dim", dim());
  the_wrist_turns_up();
  s.done();
}

// The switch of the alarm and of the timer lies in the row of buttons, half and a quarter of a target below the
// middle of the face.
constexpr crui::point answer{across / 2, across / 2 + tok.size.target->raw() * 3 / 4};

constexpr crui::counter seven{7 * 60};  // in minutes, as the alarm counts

// The runner takes a long sleep for a scenario that hangs, so a minute passes a second at a time.
crui::task<> minutes(int count) {
  constexpr int seconds_a_minute = 60;
  for (int i = 0; i < count * seconds_a_minute; ++i) co_await crui::sleep(1 * sec);
}

crui::task<> it_stays_lit_until_the_answer(crui::scenario& s, const char* what, bool (*calls)()) {
  s.expect(what, calls());
  s.expect("The screen is lit", lit());
  s.step("Let it wait for two minutes");
  co_await minutes(2);
  s.expect("It is still lit", calls() && lit());
}

crui::task<> it_rests_again(crui::scenario& s, stage on) {
  co_await crui::sleep(until_dim);
  s.expect("The screen is dim", dim());
  co_await crui::sleep(until_off);
  s.expect("Then it is off", off(on));
  the_wrist_turns_up();
}

crui::task<> an_alarm_wakes(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Set the alarm for seven, a minute from now");
  const crui::counter alarm_before = kept.alarm.get();
  const char* const clock_before   = clock.get();
  clock                            = "06:59";
  kept.alarm                       = seven;
  kept.alarm_on                    = true;
  co_await lower_the_arm(s);
  s.expect("The screen is off", off(on));
  s.step("It is seven");
  clock = "07:00";
  co_await crui::sleep(settled);
  s.expect("The alarm is on the screen", shows(on, "WAKE UP"));
  co_await it_stays_lit_until_the_answer(s, "The alarm rings", &alarm_rings);
  s.step("Tap the switch");
  co_await tap(on, answer);
  s.expect("The first tap ends it", !alarm_rings() && lit());
  co_await it_rests_again(s, on);
  kept.alarm_on = false;
  kept.alarm    = alarm_before;
  clock         = clock_before;
  s.done();
}

crui::task<> a_timer_wakes(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  const crui::rest_when rests_before = kept.rests.get();
  const crui::counter timer_before   = kept.timer.get();
  kept.rests                         = crui::rest_when::away_or_still;
  s.step("Start a timer of one minute, and go back to the face");
  nav.go(screen::timer);
  co_await crui::sleep(settled);
  co_await turn(on, 1 - longest_timer.value);
  co_await tap(on, answer);
  show_the_face();
  co_await crui::sleep(settled);
  s.expect("It runs, and the face is shown", timer_runs.get() && nav.current() == screen::home);
  s.step("Lower the arm, and lay the watch down when the screen is off");
  the_arm_goes_down();
  co_await crui::sleep(until_off);
  the_watch_lies_still();
  s.expect("The screen is off", off(on) && timer_runs.get());
  s.step("Wait until the minute is over");
  co_await minutes(1);
  s.expect("The timer is on the screen", shows(on, "TIME IS UP"));
  co_await it_stays_lit_until_the_answer(s, "The time is up", &timer_is_up);
  s.step("Tap the button, and lower the arm");
  co_await tap(on, answer);
  s.expect("The first tap ends it", !timer_is_up() && lit());
  the_arm_goes_down();
  s.expect("The screen is dim", dim());
  co_await crui::sleep(until_off);
  s.expect("Then it is off", off(on));
  the_wrist_turns_up();
  kept.rests = rests_before;
  kept.timer = timer_before;
  s.done();
}

bool a_code_is_asked() { return *pairing_code.get() != 0; }

crui::task<> a_phone_that_pairs_wakes(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  co_await lower_the_arm(s);
  s.expect("The screen is off", off(on));
  s.step("A phone asks to pair");
  pairing_code = "123456";
  co_await crui::sleep(settled);
  s.expect("The code is on the screen", shows(on, "123456"));
  co_await it_stays_lit_until_the_answer(s, "The code waits", &a_code_is_asked);
  s.step("The phone has the code");
  pairing_code = "";
  co_await crui::sleep(settled);
  s.expect("The code is gone, and the screen is lit", !shows(on, "123456") && lit());
  co_await it_rests_again(s, on);
  s.done();
}

constexpr entry all[]{
  {"rest_arm", "The arm goes down and comes up", &the_arm_goes_down_and_up},
  {"rest_touch", "A touch on a dark screen only lights it", &a_touch_only_wakes},
  {"rest_bezel", "The bezel lights a dark screen and does nothing else", &the_bezel_only_wakes},
  {"rest_message", "An arriving mail lights the screen for a while", &a_message_wakes},
  {"rest_torch", "The torch keeps its light", &the_torch_stays_lit},
  {"rest_alarm", "An alarm lights the screen until it is switched off", &an_alarm_wakes},
  {"rest_timer", "A timer whose time is up lights the screen until it is answered", &a_timer_wakes},
  {"rest_pairing",
   "The code of a phone lights the screen until it is typed",
   &a_phone_that_pairs_wakes},
  {"rest_levels", "Each level of the setting", &each_level_of_the_setting},
};

}  // namespace

std::span<const entry> rest_scenarios() { return all; }

}  // namespace watch::scenarios
