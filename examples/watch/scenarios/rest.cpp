// The screen rests while nobody looks at the watch, and comes back when somebody does. The scenario says what
// the motion sensor of a watch would: the arm goes down, the watch lies still, the wrist turns up.

#include "scenarios.hpp"

#include "../messages.hpp"
#include "../screens/apps.hpp"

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

constexpr entry all[]{
  {"rest_arm", "The arm goes down and comes up", &the_arm_goes_down_and_up},
  {"rest_touch", "A touch on a dark screen only lights it", &a_touch_only_wakes},
  {"rest_bezel", "The bezel lights a dark screen and does nothing else", &the_bezel_only_wakes},
  {"rest_message", "An arriving mail lights the screen for a while", &a_message_wakes},
  {"rest_torch", "The torch keeps its light", &the_torch_stays_lit},
  {"rest_levels", "Each level of the setting", &each_level_of_the_setting},
};

}  // namespace

std::span<const entry> rest_scenarios() { return all; }

}  // namespace watch::scenarios
