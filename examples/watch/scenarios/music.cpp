// The player as its wearer meets it, with the scenario in the platform's place: it tells the page what plays
// and takes the wishes.

#include "scenarios.hpp"

#include "../screens/pages.hpp"

#include <crui/png.hpp>

#include <chrono>

namespace watch::scenarios {

namespace {

using namespace std::chrono_literals;

constexpr music_told first{"SLOW RIVER", "An Invented Band", 10s, 200s, true};
constexpr music_told second{"SECOND SONG", "Another Invented Band", 0s, 180s, true};

crui::task<> open_the_player(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Open the player, with a platform that plays a track");
  set_music(first);
  nav.go(screen::media);
  co_await crui::sleep(settled);
  s.expect(
    "The player shows the track", shows(on, "SLOW RIVER") && shows(on, "0:10") && shows(on, "3:20")
  );
}

// The filled button under the times: the lowest of the column.
crui::task<> press_the_button(stage on) {
  const crui::area where = crui::track<2>{crui::widget_with_text(on.display, "0:10")}.first().where;
  co_await tap(on, {across / 2, where.y + where.height + tok.size.target->raw() / 2});
}

crui::task<> pause_and_next(crui::scenario& s, stage on) {
  co_await open_the_player(s, on);
  s.step("Press pause");
  co_await press_the_button(on);
  const music_wishes paused = take_music_wishes();
  s.expect("The platform is asked to pause", paused.play == false && paused.steps == 0);
  s.expect("The player shows that it is paused", !music_plays());
  s.step("Press play");
  co_await press_the_button(on);
  const music_wishes resumed = take_music_wishes();
  s.expect("The platform is asked to go on", resumed.play == true);
  s.step("Swipe to the left");
  co_await swipe(on, -1);
  const music_wishes next = take_music_wishes();
  s.expect("The platform is asked for the next track", next.steps == 1 && !next.play);
  s.expect("The page waits for the platform", shows(on, "SLOW RIVER"));
  set_music(second);
  co_await crui::sleep(settled);
  s.expect("It shows the track the platform tells", shows(on, "SECOND SONG") && shows(on, "0:00"));
  s.done();
}

crui::task<> previous(crui::scenario& s, stage on) {
  co_await open_the_player(s, on);
  s.step("Swipe to the right");
  co_await swipe(on, 1);
  const music_wishes wished = take_music_wishes();
  s.expect("The platform is asked for the track before", wished.steps == -1 && !wished.play);
  s.expect("The player stays open", nav.current() == screen::media);
  s.done();
}

crui::task<> louder(crui::scenario& s, stage on) {
  co_await open_the_player(s, on);
  const int before = kept.volume.get().value;
  const auto quiet = crui::encode_png(on.display.screen());
  s.step("Turn the bezel two steps");
  co_await turn(on, 2);
  s.expect(
    "The volume is two steps louder", kept.volume.get().value == before + 2 * volume_step.value
  );
  s.expect("The face shows it", crui::encode_png(on.display.screen()) != quiet);
  const music_wishes wished = take_music_wishes();
  s.expect("The track stays", !wished.play && wished.steps == 0 && shows(on, "SLOW RIVER"));
  s.step("Turn it back");
  co_await turn(on, -2);
  s.expect("The face is as it was", crui::encode_png(on.display.screen()) == quiet);
  s.done();
}

crui::task<> goes_on(crui::scenario& s, stage on) {
  co_await open_the_player(s, on);
  s.step("Leave the player by a swipe up from the bottom edge");
  co_await pull_up(on);
  s.expect("The player is left", nav.current() != screen::media);
  const music_wishes wished = take_music_wishes();
  s.expect("Nothing asks the platform to stop", !wished.play && wished.steps == 0);
  s.expect("The track still plays", music_plays());
  s.done();
}

crui::task<> none(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Open the player, with a platform that found no music on the card");
  set_no_music();
  nav.go(screen::media);
  co_await crui::sleep(settled);
  s.expect("The page says there is no music", shows(on, "NO MUSIC"));
  s.step("Swipe to the left");
  co_await swipe(on, -1);
  const music_wishes wished = take_music_wishes();
  s.expect("Nothing is asked of the platform", !wished.play && wished.steps == 0);
  s.done();
}

constexpr entry journeys[] = {
  {"music_pause_and_next", "The wearer pauses, goes on and takes the next track", &pause_and_next},
  {"music_previous", "A swipe to the right is the track before", &previous},
  {"music_volume", "The bezel is the volume, and the ring shows it", &louder},
  {"music_goes_on", "The song goes on after the player is left", &goes_on},
  {"music_none", "The card holds no music", &none},
};

}  // namespace

std::span<const entry> music_scenarios() { return journeys; }

}  // namespace watch::scenarios
