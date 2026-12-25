// What the wearer has set comes back after a restart, and what starts anew each time does not. The first
// scenario sets everything as a wearer does; the second runs in another process with the same store.

#include "scenarios.hpp"

#include "../screens/apps.hpp"
#include "../screens/pages.hpp"
#include "../screens/running.hpp"

namespace watch::scenarios {

namespace {

// Past the time a changed setting rests before it is written.
constexpr crui::duration written = 3000 * ms;

constexpr std::chrono::sys_days a_wednesday{std::chrono::year{2026} / 9 / 2};
constexpr std::chrono::sys_days the_next_day = a_wednesday + std::chrono::days{1};
// What a phone or a time server might say, and no store keeps.
constexpr std::chrono::sys_days no_real_day{std::chrono::year{30'000} / 1 / 1};
constexpr int day_number(std::chrono::sys_days day) {
  return static_cast<int>(day.time_since_epoch().count());
}

crui::task<> open(screen which) {
  nav.go(which);
  co_await crui::sleep(settled);
}

crui::task<> everything_is_set(crui::scenario& s, stage on) {
  set_day(a_wednesday);
  co_await start_at_the_face(s, on);
  s.step("Turn the bezel four steps louder");
  co_await turn(on, 4);
  s.step("In the quick settings tap PHONE, POP-UPS, SOUND, LIGHT and RAISE");
  show_the_face();
  co_await pull_down(on);
  co_await tap_on(s, on, "PHONE");
  co_await tap_on(s, on, "POP-UPS");
  co_await tap_on(s, on, "SOUND");
  co_await tap_on(s, on, "LIGHT 3");
  co_await tap_on(s, on, "RAISE");
  s.step("Set the alarm two hours later");
  co_await open(screen::alarm);
  co_await turn(on, 2);
  kept.alarm_on = true;
  s.step("Make the timer three minutes longer");
  co_await open(screen::timer);
  co_await turn(on, 3);
  s.step("Drink three glasses of water");
  co_await open(screen::water);
  co_await turn(on, 3);
  s.step("Choose the largest street names");
  set_map_names(map_names::twice);
  s.step("Hold a finger on the map and tap DARK");
  co_await open(screen::map);
  co_await press_long(on, centre);
  co_await tap_on(s, on, "DARK");
  s.step("Light the torch, and wait");
  co_await open(screen::torch);
  s.expect("The torch is lit", torch_is_on());
  s.expect("The panel is as bright as it can be", panel_light.get().value == 100);
  co_await crui::sleep(written);
  s.done();
}

crui::task<> everything_is_back(crui::scenario& s, stage on) {
  s.step("Start the watch again");
  s.expect("The torch is dark", !torch_is_on());
  s.expect("The panel is at its dimmest level", panel_light.get().value == light_of_level[0].value);
  s.step("Turn the bezel a step");
  co_await turn(on, 1);
  s.expect("The volume goes on from 60", shows(on, "65"));
  s.step("Look at the quick settings");
  show_the_face();
  co_await pull_down(on);
  s.expect("The light stands at its dimmest", shows(on, "LIGHT 1"));
  s.expect("The screen rests also while the watch lies still", shows(on, "+ STILL"));
  s.expect("The phone and the pop-ups are off", !kept.phone.get() && !kept.popups.get());
  s.expect("A call blinks, with no sound", kept.call.get() == call_by::blink && shows(on, "BLINK"));
  s.step("Look at the timer, the water and the map's names");
  co_await open(screen::timer);
  s.expect("The timer stands at eight minutes", shows(on, "08:00"));
  set_day(a_wednesday);
  co_await open(screen::water);
  s.expect("Three glasses are counted on the same day", glasses_drunk() == 3);
  set_day(the_next_day);
  s.expect("None is on the next", glasses_drunk() == 0);
  set_day(no_real_day);
  s.expect(
    "A day no calendar has is not taken", kept.glasses_day.get().value == day_number(the_next_day)
  );
  s.expect("The street names are twice as large", map_names_chosen() == map_names::twice);
  s.expect("The map is still dark", kept.map_dark.get());
  show_the_face();
  co_await crui::sleep(settled);
  s.step("Wait for nine, with the alarm's page never opened");
  clock = "09:00";
  co_await crui::sleep(settled);
  s.expect("The alarm rings", alarm_rings() && nav.current() == screen::alarm);
  s.expect("It shows the time it was set to", shows(on, "09:00"));
  s.done();
}

// The store of an earlier watch that was muted: the watch stays silent, and the wearer can give it sound.
crui::task<> a_mute_stays_silent(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Look at the quick settings of a watch that was muted");
  co_await pull_down(on);
  s.expect("It calls with a blink, and no sound", shows(on, "BLINK") && speaker_silent());
  s.step("Tap the tile round to SOUND, and wait");
  co_await tap_on(s, on, "BLINK");
  co_await tap_on(s, on, "BOTH");
  s.expect("It calls with sound", shows(on, "SOUND") && !speaker_silent());
  co_await crui::sleep(written);
  s.done();
}

// A store that says the sound is on: from an earlier watch, or after the wearer's later choice.
crui::task<> sound_stays_on(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Look at the quick settings");
  co_await pull_down(on);
  s.expect("It calls with sound", shows(on, "SOUND") && !speaker_silent());
  s.done();
}

constexpr entry all[]{
  {"settings_set", "Everything a wearer can set, set", &everything_is_set},
  {"settings_kept", "What was set is back after a restart", &everything_is_back},
  {"settings_was_muted", "A watch that was muted stays silent", &a_mute_stays_silent},
  {"settings_was_loud", "A watch that was not muted calls with sound", &sound_stays_on},
};

}  // namespace

std::span<const entry> settings_scenarios() { return all; }

}  // namespace watch::scenarios
