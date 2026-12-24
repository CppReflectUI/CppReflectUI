// Which network the board joins, which it keeps, and what it tells of each.
#include "networks.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

using namespace board;

void check(bool holds, const char* what) {
  if (holds) return;
  std::printf("FAIL: %s\n", what);
  std::exit(1);
}

net_name name(std::string_view text) {
  net_name n;
  put(text, n);
  return n;
}
net_word word(std::string_view text) {
  net_word w;
  put(text, w);
  return w;
}
heard_network heard(std::string_view text, int dbm, net_lock lock = net_lock::word) {
  return {.name = name(text), .dbm = static_cast<std::int8_t>(dbm), .lock = lock, .channel = 1};
}
net_is told_of(const told_networks& all, std::string_view text) {
  for (std::size_t i = 0; i < all.count; ++i)
    if (text_of(all.all[i].name) == text) return all.all[i].is;
  check(false, "the network is told");
  return net_is::away;
}
bool picks(networks& n, std::string_view text) {
  const auto one = n.pick();
  return one && text_of(one->name) == text;
}

void the_strongest_known_one_is_joined() {
  networks n;
  n.keep({name("home"), word("aaaaaaaa")});
  n.keep({name("work"), word("bbbbbbbb")});
  const std::array around{heard("home", -80), heard("cafe", -40), heard("work", -60), heard("home", -55), heard("", -30)};
  n.hears(around);
  check(picks(n, "home"), "a name heard twice counts as its strongest");
  n.failed(net_trouble::refused);
  n.hears(around);
  check(picks(n, "work"), "one that failed lets the next one try");
  check(!n.joined(), "a known one that is joined changes nothing that is kept");
  check(picks(n, "home"), "and all are tried again after that");
  check(picks(n, "work") && !n.pick() && picks(n, "home"), "a round ends, and the next begins anew");
}

void a_given_one_is_kept_when_it_was_joined() {
  networks n;
  told_networks told{};
  n.hears(std::array{heard("new", -60)});
  check(n.give(name("new"), word("wrong-one")) && n.take_the_given(), "it is given");
  n.tell(told, false, true);
  check(told_of(told, "new") == net_is::joining, "it is being joined");
  n.failed(net_trouble::refused);
  n.tell(told, false, false);
  check(told_of(told, "new") == net_is::refused && n.known().empty() && !told.all[0].known, "a refused one is not kept");
  check(n.give(name("new"), word("right-one")) && n.take_the_given(), "it is given");
  check(n.joined() && n.known().size() == 1, "a joined one is");
  n.tell(told, true, false);
  check(told_of(told, "new") == net_is::joined && told.all[0].known, "and told");
  n.give(name("new"), {});
  const auto own = n.take_the_given();
  check(own && std::string_view{own->word.data()} == "right-one", "with no password its own is taken");
}

void a_refusal_is_told_until_that_network_is_tried_again() {
  networks n;
  told_networks told{};
  n.keep({name("home"), word("12345678")});
  n.hears(std::array{heard("new", -50), heard("home", -60)});
  check(n.give(name("new"), word("wrong-one")) && n.take_the_given(), "it is given");
  n.failed(net_trouble::refused);
  check(picks(n, "home") && !n.joined(), "the board goes back to the one it knows");
  n.tell(told, true, false);
  check(told_of(told, "home") == net_is::joined && told_of(told, "new") == net_is::refused, "and still says what came of the new one");
  check(n.give(name("new"), word("right-one")) && n.take_the_given(), "it is given");
  n.joined();
  n.tell(told, true, false);
  check(told_of(told, "new") == net_is::joined, "until it is joined");
}

void a_password_is_never_left_out_in_silence() {
  networks n;
  n.hears(std::array{heard("lock", -50), heard("cafe", -60, net_lock::open)});
  check(!n.give(name("lock"), {}) && !n.take_the_given(), "a locked one is not joined as an open one");
  check(!n.give(name("gone"), {}), "nor is one that is not heard");
  check(n.give(name("cafe"), {}) && n.take_the_given(), "an open one is");
  n.hears(std::array{heard("lock", -70), heard("lock", -20, net_lock::open)});
  check(!n.give(name("lock"), {}), "nor is one whose name a stronger open sender bears too");
}

void a_network_that_waits_is_not_the_one_that_is_joined() {
  networks n;
  told_networks told{};
  n.keep({name("home"), word("12345678")});
  n.hears(std::array{heard("home", -50), heard("new", -60)});
  check(picks(n, "home"), "home is tried");
  n.give(name("new"), word("12345678"));
  check(!n.joined() && n.known().size() == 1, "an address of home keeps nothing of the new one");
  n.tell(told, true, false);
  check(told_of(told, "home") == net_is::joined && told_of(told, "new") == net_is::joining, "each is told as it is");
}

void a_forgotten_network_leaves_nothing_waiting() {
  networks n;
  n.keep({name("home"), word("12345678")});
  n.give(name("home"), word("87654321"));
  check(n.drop(name("home")) && !n.take_the_given() && !n.joined() && n.known().empty(), "one that waits");
  n.keep({name("home"), word("12345678")});
  n.give(name("home"), word("87654321"));
  n.take_the_given();
  check(n.drop(name("home")) && !n.joined() && n.known().empty(), "and one that is tried");
}

void the_newest_five_are_kept() {
  networks n;
  for (const char* one : {"a", "b", "c", "d", "e", "f", "c"}) n.keep({name(one), word("12345678")});
  std::string all;
  for (const known_network& one : n.known()) all += one.name.data();
  check(all == "cfedb", "the oldest goes, and one that comes again is the newest");
  check(n.drop(name("e")) && !n.drop(name("e")) && n.known().size() == 4, "one is forgotten once");
  networks again;
  again.restore(n.known());
  check(again.known().size() == 4 && text_of(again.known()[3].name) == "b", "and the rest is read back");
}

void each_is_told_as_it_is() {
  networks n;
  told_networks told{};
  n.keep({name("away"), word("12345678")});
  n.keep({name("near"), word("12345678")});
  n.hears(std::array{heard("firm", -50, net_lock::other), heard("near", -70), heard("cafe", -90, net_lock::open), heard("lock", -60)});
  n.tell(told, false, false);
  check(told.count == 5 && text_of(told.all[0].name) == "firm" && text_of(told.all[4].name) == "away",
        "the strongest first, and the ones out of reach last");
  check(told_of(told, "firm") == net_is::unsupported && told_of(told, "near") == net_is::known &&
          told_of(told, "cafe") == net_is::open && told_of(told, "lock") == net_is::locked &&
          told_of(told, "away") == net_is::away, "each as it is");
  check(told.all[0].bars == 3 && told.all[3].bars == 0, "with its bars");
  const auto back = n.name_of(told.all[4].id);
  check(back && text_of(*back) == "away" && !n.name_of(12345), "a number leads back to its name");
  const std::uint32_t near = told.all[2].id;
  n.hears(std::array{heard("other", -40), heard("near", -30)});
  n.tell(told, false, false);
  check(text_of(told.all[0].name) == "near" && told.all[0].id == near && told.all[1].id != near, "and stays its own");
}

}  // namespace

int main() {
  the_strongest_known_one_is_joined();
  a_given_one_is_kept_when_it_was_joined();
  a_refusal_is_told_until_that_network_is_tried_again();
  a_password_is_never_left_out_in_silence();
  a_network_that_waits_is_not_the_one_that_is_joined();
  a_forgotten_network_leaves_nothing_waiting();
  the_newest_five_are_kept();
  each_is_told_as_it_is();
  std::puts("ok");
  return 0;
}
