// The journeys that choose a drink and set the cup.

#include "journeys.hpp"

#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/scenario.hpp>

namespace coffee {
namespace {

// Taps that take a strength or a size from the middle past either end of its range.
constexpr int past_the_end = 5;

// From the drinks to the cup of an espresso.
crui::task<> go_to_the_cup(crui::scenario& s, stage user) {
  co_await crui::sleep(settled);
  s.step("Tap NEXT");
  co_await tap(user, middle_of(user, "NEXT"));
  s.expect("Your cup is on the screen", reads(user, "YOUR CUP"));
}

crui::task<> tap_times(stage user, crui::point at, int times) {
  for (int i = 0; i < times; ++i) co_await tap(user, at);
}

}  // namespace

crui::task<> choose_a_drink(crui::scenario& s, stage user) {
  co_await crui::sleep(settled);
  s.step("Look at the drinks");
  co_await crui::sleep(settled);
  s.expect("The drinks and their prices are on the screen", reads(user, "LATTE"));
  s.step("Tap CAPPUCCINO");
  co_await tap(user, middle_of(user, "CAPPUCCINO"));
  s.expect("The cappuccino is chosen", chosen.get() == drink::cappuccino);
  s.step("Tap NEXT");
  co_await tap(user, middle_of(user, "NEXT"));
  s.expect("Your cup is a cappuccino", reads(user, "YOUR CUP") && reads(user, "CAPPUCCINO"));
  s.done();
}

crui::task<> set_the_cup(crui::scenario& s, stage user) {
  co_await go_to_the_cup(s, user);
  s.step("Tap plus beside the strength");
  co_await tap(user, button_under(user, "3 of 5 · Medium", true));
  s.expect("The coffee is strong", reads(user, "4 of 5 · Strong"));
  s.step("Tap plus beside the size");
  co_await tap(user, button_under(user, "20 to 60 mL", true));
  s.expect("The cup holds 50 mL", reads(user, "50"));
  s.step("Swipe to the right");
  co_await drag(user, middle_of(user, "YOUR CUP"), {width / 2, 0});
  s.expect("The drinks are back", reads(user, "CHOOSE A DRINK"));
  s.done();
}

crui::task<> meet_the_limits(crui::scenario& s, stage user) {
  co_await go_to_the_cup(s, user);
  s.step("Tap plus beside the strength five times");
  co_await tap_times(user, button_under(user, "3 of 5 · Medium", true), past_the_end);
  s.expect("The strength stops at Intense", reads(user, "5 of 5 · Intense"));
  s.step("Tap minus beside the size five times");
  co_await tap_times(user, button_under(user, "SIZE", false), past_the_end);
  s.expect("The size stops at 20 mL", reads(user, "20"));
  s.done();
}

}  // namespace coffee
