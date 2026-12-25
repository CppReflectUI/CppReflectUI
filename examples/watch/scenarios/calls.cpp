// How an alarm and a timer call: the tile of the quick settings that chooses sound, a blinking panel or
// both, what the panel and the speaker do then, and what a platform with a motor adds.

#include "scenarios.hpp"

#include "../screens/pages.hpp"
#include "../screens/running.hpp"

#include <array>

namespace watch::scenarios {

namespace {

// The switch of the alarm and of the timer: three quarters of a target below the middle of the face.
constexpr crui::point answer{across / 2, across / 2 + tok.size.target->raw() * 3 / 4};

constexpr crui::counter seven{7 * 60};  // in minutes, as the alarm counts
constexpr crui::counter middle_level{2};
constexpr crui::duration half_a_blink{tok.duration.blink->ms / 2};
constexpr crui::duration looks_for_the_call = 100 * ms;

// The lights of the panel in the middle of four seconds, one after the other.
using lights = std::array<int, 4>;

constexpr int full   = light_of_level[2].value;
constexpr int low    = light_of_level[0].value;
constexpr int chosen = light_of_level[middle_level.value - 1].value;

constexpr lights blinking{full, low, full, low};
constexpr lights steady{chosen, chosen, chosen, chosen};

crui::task<> look_at_the_light(lights& seen) {
  co_await crui::sleep(half_a_blink);
  for (int& one : seen) {
    one = panel_light.get().value;
    co_await crui::sleep(*tok.duration.blink);
  }
}

// Whether the word of the tile is narrower than the tile.
bool fits(stage on, std::string_view word) {
  const crui::obj label = crui::widget_with_text(on.display, word);
  return label && crui::track<2>{label}.first().where.width <= tok.size.target->raw();
}

constexpr std::array<const char*, 3> without_a_motor{"SOUND", "BLINK", "BOTH"};
constexpr std::array<const char*, 7> with_a_motor{
  "SOUND", "BLINK", "BOTH", "BUZZ", "S + BUZZ", "B + BUZZ", "ALL"
};

// Taps the tile through `words` and once more, which brings the first back.
crui::task<> go_round(crui::scenario& s, stage on, std::span<const char* const> words) {
  for (std::size_t i = 0; i < words.size(); ++i) {
    s.expect("The tile says its way, and the word fits it", fits(on, words[i]));
    co_await tap_on(s, on, words[i]);
  }
  s.expect("After the last comes the first", shows(on, words.front()));
}

crui::task<> the_tile_goes_round(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Open the quick settings");
  co_await pull_down(on);
  s.expect("A new watch calls with sound", kept.call.get() == call_by::sound && shows(on, "SOUND"));
  s.step("Tap the tile through its ways");
  co_await go_round(s, on, without_a_motor);
  const picture first = picture_of(on);
  s.step("Tap it once, and look, and go round again");
  co_await tap_on(s, on, "SOUND");
  s.expect("The screen changed", differ(first, picture_of(on)));
  co_await tap_on(s, on, "BLINK");
  co_await tap_on(s, on, "BOTH");
  s.expect("It is as it was", same(first, picture_of(on)));
  s.done();
}

crui::task<> a_motor_adds_its_ways(crui::scenario& s, stage on) {
  has_motor = true;
  co_await start_at_the_face(s, on);
  s.step("Open the quick settings of a watch with a motor");
  co_await pull_down(on);
  s.step("Tap the tile through its ways");
  co_await go_round(s, on, with_a_motor);
  s.step("Let the alarm ring by vibration alone");
  kept.call   = call_by::vibration;
  alarm_calls = true;
  s.expect("The motor is asked, and the speaker is not", vibrates_now() && !rings_now());
  kept.call = call_by::sound;
  s.expect("With sound alone the motor rests", !vibrates_now() && rings_now());
  s.step("Keep vibration alone, on a watch without a motor");
  kept.call = call_by::vibration;
  has_motor = false;
  s.expect("No motor is asked", !vibrates_now() && rings_now());
  alarm_calls = false;
  co_await crui::sleep(settled);
  s.expect("It calls with sound", shows(on, "SOUND") && !speaker_silent());
  s.step("Keep a blink with vibration");
  kept.call = call_by::blink_and_vibration;
  co_await crui::sleep(settled);
  s.expect("It blinks, with no sound", shows(on, "BLINK") && speaker_silent());
  s.done();
}

// Rings the alarm by `way` at the middle level of light, looks at the panel, and answers.
crui::task<> an_alarm_calls(crui::scenario& s, stage on, call_by way, lights& seen, bool& rang) {
  kept.brightness = middle_level;
  kept.call       = way;
  kept.alarm      = seven;
  kept.alarm_on   = true;
  clock           = "06:59";
  co_await start_at_the_face(s, on);
  s.step("It is seven");
  clock = "07:00";
  co_await look_at_the_light(seen);
  s.expect("The alarm is on the screen", shows(on, "WAKE UP"));
  rang = rings_now();
  s.step("Tap the switch");
  co_await tap(on, answer);
  s.expect("The alarm is answered", !alarm_rings() && !rings_now());
  lights after{};
  co_await look_at_the_light(after);
  s.expect("The panel is steady again", after == steady);
}

crui::task<> an_alarm_blinks(crui::scenario& s, stage on) {
  lights seen{};
  bool rang = true;
  co_await an_alarm_calls(s, on, call_by::blink, seen, rang);
  s.expect("Each second the panel changed between full and dim", seen == blinking);
  s.expect("The speaker was not asked to ring", !rang);
  s.done();
}

crui::task<> an_alarm_sounds(crui::scenario& s, stage on) {
  lights seen{};
  bool rang = false;
  co_await an_alarm_calls(s, on, call_by::sound, seen, rang);
  s.expect("The panel did not blink", seen == steady);
  s.expect("The speaker was asked to ring", rang);
  s.done();
}

crui::task<> a_timer_blinks_and_sounds(crui::scenario& s, stage on) {
  kept.brightness = middle_level;
  kept.call       = call_by::sound_and_blink;
  co_await start_at_the_face(s, on);
  s.step("Start a timer of one minute, and go back to the face");
  nav.go(screen::timer);
  co_await crui::sleep(settled);
  co_await turn(on, 1 - longest_timer.value);
  co_await tap(on, answer);
  show_the_face();
  s.step("Wait until the minute is over");
  while (!timer_is_up()) co_await crui::sleep(looks_for_the_call);
  lights seen{};
  co_await look_at_the_light(seen);
  s.expect("The timer is on the screen", shows(on, "TIME IS UP"));
  s.expect("Each second the panel changed between full and dim", seen == blinking);
  s.expect("The speaker was asked to ring", rings_now());
  s.step("Tap the button");
  co_await tap(on, answer);
  s.expect("The time is answered", !timer_is_up() && !rings_now());
  lights after{};
  co_await look_at_the_light(after);
  s.expect("The panel is steady again", after == steady);
  s.done();
}

constexpr entry journeys[] = {
  {"call_tile", "The tile chooses how a call is made", &the_tile_goes_round},
  {"call_motor", "A platform with a motor offers vibration", &a_motor_adds_its_ways},
  {"call_alarm_blink", "An alarm that blinks and makes no sound", &an_alarm_blinks},
  {"call_alarm_sound", "An alarm that sounds and does not blink", &an_alarm_sounds},
  {"call_timer_both", "A timer that sounds and blinks", &a_timer_blinks_and_sounds},
};

}  // namespace

std::span<const entry> call_scenarios() { return journeys; }

}  // namespace watch::scenarios
