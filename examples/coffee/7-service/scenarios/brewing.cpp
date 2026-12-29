// The journeys that brew, and stop a brewing.

#include "journeys.hpp"

#include <crui/crui.hpp>
#include <crui/scenario.hpp>

namespace coffee {
namespace {

// Past the 25 seconds that an espresso brews, and the page that lands the cup.
constexpr crui::duration espresso_brewed = 28000 * crui::ms;

// Past the 10 seconds after which the finished cup leaves by itself.
constexpr crui::duration left_alone = 11000 * crui::ms;

// Sooner than the second a hold takes, and later than it.
constexpr crui::duration too_short   = 500 * crui::ms;
constexpr crui::duration long_enough = 1500 * crui::ms;

// From the drinks to an espresso that brews.
crui::task<> brew_an_espresso(crui::scenario& s, stage user) {
  co_await crui::sleep(settled);
  s.step("Tap NEXT, then BREW");
  co_await tap(user, middle_of(user, "NEXT"));
  co_await tap(user, middle_of(user, "BREW"));
  s.expect("The machine is brewing", reads(user, "BREWING"));
}

}  // namespace

crui::task<> brew_a_cup(crui::scenario& s, stage user) {
  co_await brew_an_espresso(s, user);
  s.step("Wait for the coffee");
  co_await crui::sleep(espresso_brewed);
  s.expect("The machine says READY", reads(user, "READY"));
  s.step("Leave the cup page alone");
  co_await crui::sleep(left_alone);
  s.expect("The drinks are back", reads(user, "CHOOSE A DRINK"));
  s.done();
}

crui::task<> stop_a_brewing(crui::scenario& s, stage user) {
  co_await brew_an_espresso(s, user);
  s.step("Touch the ring and lift your finger at once");
  co_await hold(user, middle_of(user, "SECONDS LEFT"), too_short);
  s.expect("The machine is still brewing", reads(user, "BREWING"));
  s.step("Hold your finger on the ring");
  co_await hold(user, middle_of(user, "SECONDS LEFT"), long_enough);
  s.expect("The brewing stops and your cup is back", reads(user, "YOUR CUP"));
  s.done();
}

crui::task<> swipe_while_it_brews(crui::scenario& s, stage user) {
  co_await brew_an_espresso(s, user);
  s.step("Swipe to the right");
  co_await drag(user, middle_of(user, "BREWING"), {width / 2, 0});
  s.expect("The machine is still brewing", reads(user, "BREWING"));
  s.done();
}

}  // namespace coffee
