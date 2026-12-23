// The route and the way back: from the map's menu to the navigation, its menu back to the map, and the
// choices over the route.

#include "scenarios.hpp"

#include "../screens/pages.hpp"

namespace watch::scenarios {

namespace {

crui::task<> to_the_route(crui::scenario& s, stage on) {
  s.step("Hold a finger on the map and tap ROUTE");
  co_await press_long(on, centre);
  co_await tap_on(s, on, "ROUTE");
  s.expect("The navigation shows the street of the next turn", shows(on, "KING STREET"));
}

crui::task<> the_route_and_the_way_back(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  co_await to_the_route(s, on);
  s.step("Swipe to the side");
  co_await swipe(on, -1);
  s.expect("The navigation stays", shows(on, "KING STREET"));
  s.step("Hold a finger still on it");
  co_await press_long(on, centre);
  s.expect(
    "The key back to the map takes the place of the guidance",
    shows(on, "MAP") && !shows(on, "KING STREET")
  );
  s.expect("The hold opened nothing else", current.get() == screen::navigation);
  s.step("Tap MAP");
  co_await tap_on(s, on, "MAP");
  s.expect("The map is back", current.get() == screen::map && !shows(on, "KING STREET"));
  co_await to_the_route(s, on);
  s.step("Swipe up from the bottom edge, twice");
  co_await pull_up(on);
  co_await pull_up(on);
  s.expect("The watch shows the applications", current.get() == screen::applications);
  s.done();
}

crui::task<> the_choices_over_the_route(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  co_await to_the_route(s, on);
  s.step("Tap the guidance");
  co_await tap(on, centre);
  s.expect("The choices of the route are on the screen", shows(on, "END ROUTE"));
  s.expect("Tolls are avoided at first", tolls_are_avoided());
  const picture avoided = picture_of(on);
  s.step("Tap TOLLS");
  co_await tap_on(s, on, "TOLLS");
  s.expect("Tolls are allowed", !tolls_are_avoided());
  s.expect("The tile is drawn another way", differ(picture_of(on), avoided));
  s.step("Tap END ROUTE");
  co_await tap_on(s, on, "END ROUTE");
  s.expect("The face is on the screen", shows(on, date.get()));
  s.step("Swipe up from the bottom edge");
  co_await pull_up(on);
  s.expect("The watch shows the applications", current.get() == screen::applications);
  s.step("Tap the map's tile at the centre");
  co_await tap(on, centre);
  s.expect("A tap opens the map again", current.get() == screen::map);
  co_await to_the_route(s, on);
  s.done();
}

constexpr entry journeys[] = {
  {"route_and_back", "To the route and back to the map", &the_route_and_the_way_back},
  {"route_choices", "The choices over the route end it", &the_choices_over_the_route},
};

}  // namespace

std::span<const entry> route_scenarios() { return journeys; }

}  // namespace watch::scenarios
