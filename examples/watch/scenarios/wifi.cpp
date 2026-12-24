// The Wi-Fi: a wearer in a new place picks a network and types its password. The scenario is the platform: it
// tells the networks and takes what the wearer wants.

#include "scenarios.hpp"

#include "../wifi.hpp"

#include <array>
#include <cstring>

namespace watch::scenarios {

namespace {

constexpr wifi_id home_net{1};
constexpr wifi_id new_net{3};

void tell(wifi_is of_home, wifi_is of_new, bool new_is_known) {
  const std::array told{
    wifi_told{home_net, "Home upstairs", of_home, 0, true, false},
    wifi_told{new_net, "Neighbour 5", of_new, 3, new_is_known, false},
    wifi_told{{4}, "Cafe Corner", wifi_is::open, 1, false, true},
  };
  set_wifi(told, false);
}

crui::task<> open_the_networks(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  tell(wifi_is::away, wifi_is::locked, false);
  s.step("Pull the quick settings down and tap WI-FI");
  co_await pull_down(on);
  co_await tap_on(s, on, "WI-FI");
  s.expect("The networks are listed", nav.current() == screen::wifi && shows(on, "Neighbour 5"));
  s.expect("The watch looks around", take_wifi_wishes().look);
}

// A character: the key with its group, then the letter.
crui::task<> type(crui::scenario& s, stage on, const char* group, const char* letter) {
  co_await tap_on(s, on, group);
  co_await tap_on(s, on, letter);
}

crui::task<> type_a_password(crui::scenario& s, stage on) {
  s.step("Type kqz7-K~ and a space, with groups of letters");
  co_await type(s, on, "jkl", "k");
  co_await type(s, on, "pqrs", "q");
  co_await type(s, on, "wxyz", "z");
  co_await tap_on(s, on, "123");
  co_await type(s, on, "789", "7");
  co_await type(s, on, ".-_@", "-");
  co_await tap_on(s, on, "abc");
  co_await tap_on(s, on, "ABC");
  co_await type(s, on, "JKL", "K");
  s.expect("Six characters are too few", shows(on, "8 OR MORE"));
  co_await tap_on(s, on, "#+=");
  co_await type(s, on, "^~", "~");
  co_await tap_on(s, on, "123");
  co_await type(s, on, "0 ", "SPACE");
}

crui::task<> join_a_new_one(crui::scenario& s, stage on) {
  co_await open_the_networks(s, on);
  s.step("Tap the new network");
  co_await tap_on(s, on, "Neighbour 5");
  s.expect("The watch asks for its password", nav.current() == screen::wifi_password);
  co_await type_a_password(s, on);
  s.expect("Only the newest character could be read", shows(on, "******* "));
  s.step("Tap SHOW");
  co_await tap_on(s, on, "SHOW");
  s.expect("The password can be read", shows(on, "kqz7-K~ "));
  s.step("Tap JOIN");
  co_await tap_on(s, on, "JOIN");
  s.expect("The watch says that it joins", shows(on, "JOINING..."));
  const wifi_wishes wishes = take_wifi_wishes();
  s.expect(
    "The platform gets the network and the password",
    wishes.join && wishes.join->id.value == new_net.value &&
      std::strcmp(wishes.join->password, "kqz7-K~ ") == 0
  );
  const char* const told = wishes.join ? wishes.join->password : "";
  (void)take_wifi_wishes();
  s.expect("And the watch forgets the password then", *told == 0);
  s.step("The network lets the watch in");
  tell(wifi_is::away, wifi_is::joined, true);
  co_await crui::sleep(settled);
  s.expect("The watch says so", shows(on, "JOINED") && wifi_joined.get());
  s.step("Swipe up from the bottom edge");
  co_await pull_up(on);
  s.expect("The list is back", nav.current() == screen::wifi);
  s.done();
}

crui::task<> a_wrong_password(crui::scenario& s, stage on) {
  co_await open_the_networks(s, on);
  s.step("Join the new network with a password it does not take");
  co_await tap_on(s, on, "Neighbour 5");
  co_await type_a_password(s, on);
  co_await tap_on(s, on, "JOIN");
  tell(wifi_is::away, wifi_is::refused, false);
  co_await crui::sleep(settled);
  s.expect("The watch says why", shows(on, "WRONG PASSWORD?"));
  s.step("Tap AGAIN");
  co_await tap_on(s, on, "AGAIN");
  s.expect(
    "The password is typed anew",
    nav.current() == screen::wifi_password && shows(on, "8 OR MORE") && !shows(on, "******* ")
  );
  s.step("Go back and choose it again, while it does not answer");
  co_await pull_up(on);
  tell(wifi_is::away, wifi_is::not_found, false);
  co_await tap_on(s, on, "Neighbour 5");
  (void)take_wifi_wishes();
  co_await tap_on(s, on, "AGAIN");
  s.expect(
    "It is not joined with no password",
    !take_wifi_wishes().join && nav.current() == screen::wifi_password
  );
  s.done();
}

crui::task<> a_wrong_group(crui::scenario& s, stage on) {
  co_await open_the_networks(s, on);
  co_await tap_on(s, on, "Neighbour 5");
  s.step("Open the wrong group and tap BACK");
  co_await tap_on(s, on, "abc");
  co_await tap_on(s, on, "BACK");
  co_await type(s, on, "tuv", "u");
  s.expect("Only the letter of the right one is typed", shows(on, "u"));
  s.step("Tap DEL");
  co_await tap_on(s, on, "DEL");
  s.expect("It is gone", !shows(on, "u"));
  s.done();
}

crui::task<> open_and_forget(crui::scenario& s, stage on) {
  co_await open_the_networks(s, on);
  s.step("Tap a network with no password");
  co_await tap_on(s, on, "Cafe Corner");
  const wifi_wishes open = take_wifi_wishes();
  s.expect("It is joined at once", open.join && *open.join->password == 0);
  co_await pull_up(on);
  s.step("Tap the network of home, and FORGET twice");
  co_await tap_on(s, on, "Home upstairs");
  co_await tap_on(s, on, "FORGET");
  s.expect("One tap forgets nothing", !take_wifi_wishes().forget && shows(on, "SURE?"));
  co_await tap_on(s, on, "SURE?");
  const auto gone = take_wifi_wishes().forget;
  s.expect("The second one does", gone && gone->value == home_net.value);
  s.expect("The list is back", nav.current() == screen::wifi);
  s.done();
}

crui::task<> the_radio_does_not_run(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Wi-Fi does not start, and the wearer opens its page");
  set_no_wifi();
  co_await pull_down(on);
  co_await tap_on(s, on, "WI-FI");
  s.expect("The page says so", shows(on, "NO WI-FI"));
  s.expect("It says what helps", shows(on, "Wi-Fi did not start. Restart the watch."));
  s.expect("It does not say that it looks", !shows(on, "LOOKING..."));
  s.expect("It wants nothing of the radio", !take_wifi_wishes().look);
  s.done();
}

constexpr entry journeys[] = {
  {"wifi_join", "A new network is joined with a password typed on the watch", &join_a_new_one},
  {"wifi_refused", "A wrong password is said, and typed again", &a_wrong_password},
  {"wifi_wrong_group", "A wrong group of letters costs one tap", &a_wrong_group},
  {"wifi_open_and_forget",
   "An open network needs no password, and a known one can be forgotten",
   &open_and_forget},
  {"wifi_off", "Wi-Fi that did not start says so", &the_radio_does_not_run},
};

}  // namespace

std::span<const entry> wifi_scenarios() { return journeys; }

}  // namespace watch::scenarios
