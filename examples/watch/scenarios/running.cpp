// What runs, on the face: a tile for the song, the timer and the stopwatch, which opens its screen.

#include "scenarios.hpp"

#include "../screens/pages.hpp"
#include "../screens/running.hpp"

#include <chrono>
#include <format>
#include <string>

namespace watch::scenarios {

namespace {

using namespace std::chrono_literals;

constexpr music_told playing{"SLOW RIVER", "An Invented Band", 10s, 200s, true};
constexpr music_told paused{"SLOW RIVER", "An Invented Band", 10s, 200s, false};

// The button that starts, on the timer and on the stopwatch: they stand with a space between them.
constexpr int button_row = across / 2 + tok.size.target->raw() * 3 / 4;
constexpr crui::point starts_the_timer{across / 2, button_row};
constexpr crui::point starts_the_stopwatch{
  across / 2 + (tok.size.target->raw() + sig.space._3->raw()) / 2, button_row
};

// Longer than the face shows a paused song, and shorter.
constexpr int four = 4;
constexpr int two  = 2;

// The runner takes a long rest for a scenario that hangs, so the minutes pass a second at a time.
crui::task<> minutes(int count) {
  constexpr int seconds_a_minute = 60;
  for (int i = 0; i < count * seconds_a_minute; ++i) co_await crui::sleep(1 * sec);
}

// The stopwatch's time so far as the face writes it.
std::string time_so_far() {
  const int seconds = stopwatch_tenths() / 10;
  return std::format("{:02}:{:02}", seconds / 60, seconds % 60);
}

crui::task<> start(stage on, screen which, crui::point button) {
  nav.go(which);
  co_await crui::sleep(settled);
  co_await tap(on, button);
  co_await pull_up(on);
}

crui::task<> the_song(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.expect("Nothing runs, and the face shows its numbers", shows(on, "STEPS"));
  const picture before = picture_of(on);
  s.step("Press the bezel");
  co_await press_the_bezel(on);
  s.expect("Nothing opens", nav.current() == screen::home);
  s.step("A song plays");
  set_music(playing);
  co_await crui::sleep(settled);
  s.expect("The face shows how far it is", shows(on, "0:10"));
  s.expect("The numbers made room", !shows(on, "STEPS") && shows(on, date.get()));
  s.step("Swipe to the left over the song's tile");
  co_await swipe(on, -1);
  s.expect("The volume comes and the player does not", nav.current() == screen::home);
  co_await swipe(on, 1);
  s.step("Tap the song's tile");
  co_await tap_on(s, on, "0:10");
  s.expect("The player is open", shows(on, "SLOW RIVER") && nav.current() == screen::media);
  s.step("Swipe up from the bottom edge");
  co_await pull_up(on);
  s.expect("The face is back, with the song", shows(on, date.get()) && shows(on, "0:10"));
  s.step("Press the bezel, and go back");
  co_await press_the_bezel(on);
  s.expect("The player is open", nav.current() == screen::media);
  co_await pull_up(on);
  s.step("The platform finds no music any more");
  set_no_music();
  co_await crui::sleep(settled);
  s.expect("The face is as it was", same(picture_of(on), before));
  s.done();
}

crui::task<> a_paused_song(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("A song plays, and is paused");
  set_music(playing);
  co_await crui::sleep(settled);
  const picture while_it_plays = picture_of(on);
  set_music(paused);
  co_await crui::sleep(settled);
  s.expect("It is still on the face", shows(on, "0:10"));
  s.expect("It is drawn as paused", differ(picture_of(on), while_it_plays));
  s.step("Wait four minutes, play it again and pause it");
  co_await minutes(four);
  s.expect("It is still on the face", shows(on, "0:10"));
  set_music(playing);
  co_await crui::sleep(settled);
  set_music(paused);
  s.step("Wait two minutes more");
  co_await minutes(two);
  s.expect("The five minutes began again", shows(on, "0:10"));
  s.step("Wait four minutes more");
  co_await minutes(four);
  s.expect("The song has left, and the numbers are back", !shows(on, "0:10") && shows(on, "STEPS"));
  s.done();
}

crui::task<> all_at_once(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Start the stopwatch and the timer, and play a song");
  co_await start(on, screen::stopwatch, starts_the_stopwatch);
  co_await start(on, screen::timer, starts_the_timer);
  set_music(playing);
  s.expect("The stopwatch runs", stopwatch_runs());
  co_await crui::sleep(3 * sec);
  s.expect("The face shows the song", shows(on, "0:10"));
  s.expect("It shows the time left", shows(on, "04:56"));
  s.expect("It shows the time so far", shows(on, time_so_far()));
  s.step("Tap the timer's tile");
  co_await tap_on(s, on, "04:56");
  s.expect("The timer is open", shows(on, "TIMER") && nav.current() == screen::timer);
  s.step("Pause it and go back");
  co_await tap(on, starts_the_timer);
  co_await pull_up(on);
  s.expect(
    "Its tile is gone, and the others stay", !shows(on, timer_left.get()) && shows(on, "0:10")
  );
  s.expect("The stopwatch still counts", shows(on, time_so_far()));
  s.step("Tap the stopwatch's tile");
  co_await tap_on(s, on, stopwatch_ran.get());
  s.expect("The stopwatch is open", shows(on, "STOPWATCH") && nav.current() == screen::stopwatch);
  s.done();
}

constexpr entry journeys[] = {
  {"running_song", "A song is on the face, and a tap opens the player", &the_song},
  {"running_paused", "A paused song stays for five minutes", &a_paused_song},
  {"running_all", "The song, the timer and the stopwatch together", &all_at_once},
};

}  // namespace

std::span<const entry> running_scenarios() { return journeys; }

}  // namespace watch::scenarios
