// The watch face and its swipes: what comes over it, what lies beside it, and the bezel as the volume.

#include "scenarios.hpp"

#include "../screens/pages.hpp"
#include "../screens/sky.hpp"

namespace watch::scenarios {

namespace {

// The middle of a tile of the quick settings from the middle of the face, and the middle of a button
// of the volume: they stand with a space between them, from the tokens.
constexpr int to_a_tile   = (sig.space._3->raw() + tok.size.target->raw()) / 2;
constexpr int to_a_button = (sig.space._6->raw() + tok.size.target->raw()) / 2;
constexpr int button_row  = across / 2 + tok.size.target->raw() / 2;
constexpr crui::point torch_tile{across / 2 - to_a_tile, across / 2 + to_a_tile};
constexpr crui::point quieter{across / 2 - to_a_button, button_row};
constexpr crui::point louder{across / 2 + to_a_button, button_row};

crui::task<> the_quick_settings(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  crui::track face{crui::widget_with_text(on.display, date.get())};
  s.step("Swipe down from the top edge");
  co_await pull_down(on);
  s.expect("The quick settings are over the face", shows(on, "QUICK SETTINGS"));
  s.expect(
    "The face left downward and never turned round",
    face.moved().y > 0 && face.moved().x == 0 && face.one_way()
  );
  const picture on_first = picture_of(on);
  s.step("Tap POP-UPS");
  co_await tap_on(s, on, "POP-UPS");
  s.expect("The tile is drawn switched off", differ(picture_of(on), on_first));
  s.expect("Notifications no longer show at once", !popups_on.get());
  s.step("Tap POP-UPS again");
  co_await tap_on(s, on, "POP-UPS");
  s.expect("The screen looks as it did before", same(picture_of(on), on_first));
  s.expect("Notifications show at once again", popups_on.get());
  s.step("Swipe up from the bottom edge");
  crui::track settings{crui::widget_with_text(on.display, "QUICK SETTINGS")};
  co_await pull_up(on);
  s.expect("The face is back", shows(on, date.get()) && !shows(on, "QUICK SETTINGS"));
  s.expect(
    "The quick settings left upward and never turned round",
    settings.moved().y < 0 && settings.one_way()
  );
  s.done();
}

crui::task<> the_torch_from_its_tile(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Swipe down from the top edge and tap the torch's tile");
  co_await pull_down(on);
  co_await tap(on, torch_tile);
  s.expect("The torch opens", nav.current() == screen::torch);
  s.expect("It is lit", torch_is_on() && !shows(on, "TAP FOR LIGHT"));
  s.step("Swipe up from the bottom edge");
  co_await pull_up(on);
  s.expect("The face is back", shows(on, date.get()));
  s.expect("The torch went out", !torch_is_on());
  s.done();
}

crui::task<> the_bezel_is_the_volume(crui::scenario& s, stage on) {
  volume = crui::counter{40};
  co_await start_at_the_face(s, on);
  s.step("Turn the bezel two steps");
  co_await turn(on, 2);
  s.expect("The volume's ring is on the screen", shows(on, "VOLUME"));
  s.expect("It reads 50", shows(on, "50"));
  s.step("Turn one step back");
  co_await turn(on, -1, reads_of(2));
  s.expect("It reads 45", shows(on, "45"));
  s.step("Turn far past the end");
  co_await turn(on, 40, reads_of(2));
  s.expect("It stops at 100", shows(on, "100"));
  s.done();
}

crui::task<> the_buttons_of_the_volume(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Turn the bezel to the loudest");
  co_await turn(on, 40);
  s.expect("It reads 100", shows(on, "100"));
  s.step("Tap the plus");
  co_await tap(on, louder);
  s.expect("It stays at 100", shows(on, "100"));
  s.step("Tap the minus");
  co_await tap(on, quieter);
  s.expect("It reads 95", shows(on, "95"));
  s.step("Turn the bezel to silence and tap the minus");
  co_await turn(on, -40, reads_of(2));
  co_await tap(on, quieter);
  s.expect("It stays at 0", shows(on, "0"));
  s.step("Tap the plus");
  co_await tap(on, louder);
  s.expect("It reads 5", shows(on, "5"));
  s.done();
}

crui::task<> the_pages_beside_the_face(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Turn the bezel a step to show the volume");
  co_await turn(on, 1);
  crui::track ring{crui::widget_with_text(on.display, "VOLUME")};
  s.step("Swipe to the right");
  co_await swipe(on, 1);
  s.expect("The face is on the screen", shows(on, date.get()) && !shows(on, "VOLUME"));
  s.expect(
    "The volume left to the right and never turned round",
    ring.moved().x > 0 && ring.moved().y == 0 && ring.one_way()
  );
  crui::track face{crui::widget_with_text(on.display, date.get())};
  s.step("Swipe to the right again");
  co_await swipe(on, 1);
  s.expect("The notifications are on the screen", shows(on, "NOTIFICATIONS"));
  s.expect("The face left to the right", face.moved().x > 0 && face.one_way());
  s.step("Swipe to the right a third time");
  co_await swipe(on, 1);
  s.expect("The notifications stay", shows(on, "NOTIFICATIONS"));
  crui::track list{crui::widget_with_text(on.display, "NOTIFICATIONS")};
  s.step("Swipe to the left");
  co_await swipe(on, -1);
  s.expect("The face is back", shows(on, date.get()) && nav.current() == screen::home);
  s.expect("The notifications left to the left", list.moved().x < 0 && list.one_way());
  s.done();
}

// A swipe to the volume and one back, the second while the pages of the first still slide, a little
// later each time.
crui::task<> a_swipe_back_during_a_slide(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  const picture before = picture_of(on);
  s.expect("There is a picture of the face", !before.empty());
  constexpr crui::duration waits[] = {settled, 250 * ms, 200 * ms, 150 * ms, 100 * ms, sliding};
  for (const crui::duration wait : waits) {
    s.step("Swipe left, and right again before the slide is over");
    s.measure("the wait before the swipe back", wait.ms, "ms");
    co_await swipe(on, -1, wait);
    s.expect("The volume was taken", side.get() == beside::volume);
    co_await swipe(on, 1);
    s.expect(
      "The face is drawn as before", side.get() == beside::face && same(picture_of(on), before)
    );
  }
  s.done();
}

crui::task<> the_weather_from_the_face(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.expect("The face says how warm it is, and the sky", shows(on, "12°") && shows(on, "CLOUDY"));
  s.step("Tap the weather");
  co_await tap_on(s, on, "12°");
  s.expect("The weather is open", nav.current() == screen::weather && shows(on, "HIGH 14"));
  s.step("Swipe up from the bottom edge");
  co_await pull_up(on);
  s.expect("The face is back", shows(on, date.get()));
  s.step("Start as a watch that was told no weather");
  weather_known = false;
  co_await crui::sleep(settled);
  s.expect("The face shows no number for it", shows(on, "--") && !shows(on, "12°"));
  co_await tap_on(s, on, "--");
  s.expect("Neither does its screen", nav.current() == screen::weather && !shows(on, "HIGH 14"));
  s.done();
}

constexpr entry journeys[] = {
  {"face_quick_settings", "The quick settings come over the face and leave", &the_quick_settings},
  {"face_torch", "The torch opens from its tile and goes out", &the_torch_from_its_tile},
  {"face_volume", "The bezel on the face is the volume", &the_bezel_is_the_volume},
  {"face_volume_buttons", "The two buttons of the volume", &the_buttons_of_the_volume},
  {"face_beside", "The pages beside the face", &the_pages_beside_the_face},
  {"face_weather", "The weather on the face opens its screen", &the_weather_from_the_face},
  {"face_swipe_back", "A swipe back during a slide is taken", &a_swipe_back_during_a_slide},
};

}  // namespace

std::span<const entry> face_scenarios() { return journeys; }

}  // namespace watch::scenarios
