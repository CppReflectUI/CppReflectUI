// The filled button of the small applications: its word can be read at rest and under a finger.

#include "scenarios.hpp"

namespace watch::scenarios {

namespace {

constexpr int readable = 45;  // WCAG 2.2, 1.4.3: 4.5 to 1

// The dice's button stands for the filled buttons: they share one look.
crui::task<> the_word_under_a_finger(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Open the dice");
  current.set(screen::dice);
  co_await crui::sleep(settled);
  const crui::obj word = crui::widget_with_text(on.display, "ROLL");
  s.expect("The button says ROLL", static_cast<bool>(word));
  if (!word) co_return s.done();
  const crui::area place = crui::track<2>{word}.first().where;
  const int left_alone   = on.contrast_in_tenths(place);
  s.measure("the contrast of the word", left_alone, "tenths");
  s.expect("The word can be read", left_alone >= readable);
  s.step("Rest a finger on the button");
  on.finger.press({place.x + place.width / 2, place.y + place.height / 2});
  co_await crui::sleep(settled);
  const int pressed = on.contrast_in_tenths(place);
  s.measure("the contrast under the finger", pressed, "tenths");
  s.expect("The word can still be read", pressed >= readable);
  on.finger.release();
  s.done();
}

constexpr entry journeys[] = {
  {"button_readable", "The word on a filled button stays readable", &the_word_under_a_finger},
};

}  // namespace

std::span<const entry> button_scenarios() { return journeys; }

}  // namespace watch::scenarios
