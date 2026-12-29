// The journeys of the service page.

#include "journeys.hpp"

#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/scenario.hpp>
#include <crui/signal.hpp>

namespace coffee {
namespace {

// From the drinks to the service page, by the gear.
crui::task<> open_service(crui::scenario& s, stage user) {
  co_await crui::sleep(settled);
  s.step("Tap the gear");
  co_await tap(user, button_beside(user, "CHOOSE A DRINK"));
  s.expect("The service page is on the screen", reads(user, "SERVICE"));
}

}  // namespace

crui::task<> open_the_service_page(crui::scenario& s, stage user) {
  co_await open_service(s, user);
  s.step("Tap BACK");
  co_await tap(user, middle_of(user, "BACK"));
  s.expect("The drinks are back", reads(user, "CHOOSE A DRINK"));
  s.done();
}

crui::task<> turn_the_screen_dark(crui::scenario& s, stage user) {
  co_await open_service(s, user);
  s.step("Drag the list up to Display");
  co_await drag(user, middle_of(user, "Brightness"), {0, -height / 2});
  s.expect("The Display row is on the screen", reads(user, "DARK"));
  s.step("Tap DARK");
  co_await tap(user, middle_of(user, "DARK"));
  s.expect("The screen is dark", mode.get() == crui::signal::mode::dark);
  s.step("Tap DAY");
  co_await tap(user, middle_of(user, "DAY"));
  s.expect("The screen is light again", mode.get() == crui::signal::mode::day);
  s.done();
}

}  // namespace coffee
