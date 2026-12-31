// The route: asked for on the map, followed on the navigation, and ended by the choices over it. The
// scenario stands in for the receiver and for the route service.

#include "scenarios.hpp"

#include "../sample_route.hpp"
#include "../screens/pages.hpp"

#include <optional>

namespace watch::scenarios {

namespace {

// The guidance looks at the time once a second.
constexpr crui::duration a_second   = 1100 * ms;
constexpr crui::duration asks_again = 7000 * ms;
// Past the two seconds the watch leaves between two requests.
constexpr crui::duration between_requests = 3000 * ms;

crui::task<> the_key_of_the_route(crui::scenario& s, stage on, std::string_view key) {
  s.step("Hold a finger on the map and tap its key of the route");
  co_await press_long(on, centre);
  co_await tap_on(s, on, key);
  s.expect("The navigation is on the screen", nav.current() == screen::navigation);
}

crui::task<> stand_at(int north, int east) {
  set_the_place(from_the_shown(north, east));
  co_await crui::sleep(a_second);
}

// The map with a receiver that knows the place, GO HERE, and the service's answer.
crui::task<> to_a_route(crui::scenario& s, stage on) {
  co_await the_key_of_the_route(s, on, "GO HERE");
  s.step("Wait for the way");
  co_await stand_at(0, 0);
  s.expect("The watch says that it asks", shows(on, "Asking for a route"));
  const std::optional<route_request> asked = take_a_route_request();
  s.expect("It asks from the place", asked && asked->from == shown_place);
  s.expect("It asks once", !take_a_route_request());
  answer_with_the_sample();
  co_await crui::sleep(settled);
  s.expect("The navigation shows the street of the next turn", shows(on, "KING STREET"));
}

}  // namespace

crui::task<> the_route_is_on_the_map(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  const picture bare = picture_of(on);
  co_await to_a_route(s, on);
  s.step("Go back to the map");
  co_await press_long(on, centre);
  co_await tap_on(s, on, "MAP");
  co_await crui::sleep(settled);
  const picture with_the_way = picture_of(on);
  s.expect("The map shows the route", differ(with_the_way, bare));
  s.step("Hold a finger on the map and tap PAUSE");
  co_await press_long(on, centre);
  co_await tap_on(s, on, "PAUSE");
  s.expect("The route is drawn another way", differ(picture_of(on), with_the_way));
  s.expect("It is still on the map", differ(picture_of(on), bare));
  s.step("Leave the route by 200 metres and wait");
  co_await stand_at(200, 200);
  co_await crui::sleep(asks_again);
  s.expect("The watch asks for nothing", !take_a_route_request());
  co_await the_key_of_the_route(s, on, "ROUTE");
  s.expect("The navigation says that it is paused", shows(on, "Paused"));
  s.step("Hold a finger on it and tap GO ON");
  co_await stand_at(0, 0);
  co_await press_long(on, centre);
  co_await tap_on(s, on, "GO ON");
  s.expect("The guidance goes on", shows(on, "KING STREET"));
  s.step("Go back to the map, and stop the route there");
  co_await press_long(on, centre);
  co_await tap_on(s, on, "MAP");
  s.expect("The route is drawn as before", same(picture_of(on), with_the_way));
  co_await press_long(on, centre);
  co_await tap_on(s, on, "STOP");
  s.expect("The map stays", nav.current() == screen::map);
  s.expect("The route is gone, and the map as it was", same(picture_of(on), bare));
  s.step("Hold a finger on the map");
  co_await press_long(on, centre);
  s.expect("Its menu offers no pause", !shows(on, "PAUSE") && !shows(on, "STOP"));
  s.done();
}

crui::task<> the_route_and_the_way_back(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  co_await to_a_route(s, on);
  s.expect("The turn is 340 metres away", shows(on, "340") && shows(on, "M"));
  s.step("Swipe to the side");
  co_await swipe(on, -1);
  s.expect("The navigation stays", shows(on, "KING STREET"));
  s.step("Hold a finger still on it");
  co_await press_long(on, centre);
  s.expect(
    "The key back to the map takes the place of the guidance",
    shows(on, "MAP") && !shows(on, "KING STREET")
  );
  s.expect("The hold opened nothing else", nav.current() == screen::navigation);
  s.step("Tap MAP");
  co_await tap_on(s, on, "MAP");
  s.expect("The map is back", nav.current() == screen::map && !shows(on, "KING STREET"));
  co_await the_key_of_the_route(s, on, "ROUTE");
  s.expect("The route goes on", shows(on, "KING STREET") && !take_a_route_request());
  s.step("Swipe up from the bottom edge, twice");
  co_await pull_up(on);
  co_await pull_up(on);
  s.expect("The watch shows the applications", nav.current() == screen::applications);
  s.done();
}

crui::task<> the_route_is_followed(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  co_await to_a_route(s, on);
  s.step("Walk 140 metres");
  co_await stand_at(70, 0);
  co_await stand_at(140, 0);
  s.expect("The turn is 200 metres away", shows(on, "200"));
  s.step("Walk to the turn and on along the street");
  for (int north = 200; north < to_king_street; north += 60) co_await stand_at(north, 0);
  co_await stand_at(to_king_street, 60);
  s.expect("The end is 2.7 kilometres away", shows(on, "2.7") && shows(on, "KM"));
  s.expect("It is called the destination", shows(on, "Your destination"));
  s.step("Leave the street by 200 metres");
  for (int off = 50; off <= 200; off += 50) co_await stand_at(to_king_street + off, 60);
  for (int second = 0; second < 5; ++second) co_await stand_at(to_king_street + 200, 60);
  s.expect("The watch says so", shows(on, "Off the route"));
  s.done();
}

crui::task<> what_keeps_a_route_away(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  s.step("Open the navigation with no route");
  nav.go(screen::navigation);
  co_await crui::sleep(settled);
  s.expect("It says that there is none", shows(on, "No route"));
  s.expect("It says how to get one", shows(on, "Hold the map, then GO HERE"));
  nav.back();
  co_await crui::sleep(settled);
  co_await the_key_of_the_route(s, on, "GO HERE");
  s.expect("Without a place it says so", shows(on, "No place yet"));
  s.expect("It asks nobody", !take_a_route_request());
  s.step("The place comes, and the network does not");
  co_await stand_at(0, 0);
  s.expect("It asks for a route", take_a_route_request().has_value());
  set_no_route(answer::nothing);
  co_await crui::sleep(settled);
  s.expect("It says that there is no connection", shows(on, "No connection"));
  s.expect("It does not ask at once", !take_a_route_request());
  co_await crui::sleep(asks_again);
  s.expect("It asks again after a while", take_a_route_request().has_value());
  s.step("The service knows no way");
  set_no_route(answer::no_route);
  co_await crui::sleep(settled);
  s.expect("It says that there is none", shows(on, "No route found"));
  co_await crui::sleep(asks_again);
  s.expect("It asks no more", !take_a_route_request());
  s.done();
}

crui::task<> a_route_from_the_kept_place(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  const picture bare = picture_of(on);
  s.step("The receiver has no fix, and the watch kept the place of an earlier one");
  set_the_kept_place(shown_place);
  co_await the_key_of_the_route(s, on, "GO HERE");
  co_await crui::sleep(a_second);
  s.expect("The watch says that it asks", shows(on, "Asking for a route"));
  const std::optional<route_request> asked = take_a_route_request();
  s.expect("It asks from the kept place", asked && asked->from == shown_place);
  answer_with_the_sample();
  co_await crui::sleep(settled);
  s.expect("It says that the route starts at the last place", shows(on, "From the last place"));
  s.expect("It says what it waits for", shows(on, "Looking for satellites"));
  s.step("Go back to the map");
  co_await press_long(on, centre);
  co_await tap_on(s, on, "MAP");
  co_await crui::sleep(settled);
  s.expect("The map shows the route", differ(picture_of(on), bare));
  s.step("The receiver finds the place");
  co_await stand_at(0, 0);
  co_await the_key_of_the_route(s, on, "ROUTE");
  s.expect("The guidance leads to the next turn", shows(on, "KING STREET"));
  s.expect("It asks for no other route", !take_a_route_request());
  s.step("Tap the guidance, and tap STOP ROUTE");
  co_await tap(on, centre);
  co_await tap_on(s, on, "STOP ROUTE");
  s.expect("The face is on the screen", shows(on, date.get()));
  set_the_kept_place(std::nullopt);
  s.done();
}

crui::task<> the_choices_over_the_route(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  co_await to_a_route(s, on);
  s.step("Tap the guidance");
  co_await tap(on, centre);
  s.expect("The choices of the route are on the screen", shows(on, "STOP ROUTE"));
  s.expect(
    "They name whose data it is", shows(on, "© OpenStreetMap contributors (ODbL)\nRoute: FOSSGIS")
  );
  s.expect("The wearer goes on foot at first", kept.goes.get() == travel::on_foot);
  const picture on_foot = picture_of(on);
  s.step("Tap BIKE");
  co_await tap_on(s, on, "BIKE");
  s.expect("It leaves the service its time between two requests", !take_a_route_request());
  co_await crui::sleep(between_requests);
  set_the_place(shown_place);
  const std::optional<route_request> asked = take_a_route_request();
  s.expect("The watch asks for a way by bike", asked && asked->how == travel::by_bike);
  s.expect("The tiles are drawn another way", differ(picture_of(on), on_foot));
  s.step("Tap STOP ROUTE");
  co_await tap_on(s, on, "STOP ROUTE");
  s.expect("The face is on the screen", shows(on, date.get()));
  s.step("Swipe up from the bottom edge");
  co_await pull_up(on);
  s.expect("The watch shows the applications", nav.current() == screen::applications);
  s.step("Tap the map's tile at the centre");
  co_await tap(on, centre);
  s.expect("A tap opens the map again", nav.current() == screen::map);
  co_await the_key_of_the_route(s, on, "GO HERE");
  s.expect("The old route is gone", !shows(on, "KING STREET"));
  s.done();
}

}  // namespace watch::scenarios
