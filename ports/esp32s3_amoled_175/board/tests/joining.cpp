// The rules of joining a network, against a radio that behaves as the board's did on 2026-12-23: it takes no new
// network and looks for none while it joins one, and says a little later that a try has ended.
#include "joining.hpp"

#include <cstdio>
#include <cstdlib>
#include <random>

namespace {

using board::joining;
using board::net_step;
using board::net_trouble;

void check(bool holds, const char* what) {
  if (holds) return;
  std::printf("FAIL: %s\n", what);
  std::exit(1);
}

struct radio {
  joining rules;
  bool joins      = false;  // a try or a link
  bool looks      = false;
  bool rests      = false;
  bool ends       = false;  // the end is about to be told
  int refused     = 0;
  int set         = 0;
  int looked      = 0;

  void follow(net_step step) {
    if (step == net_step::join || step == net_step::set_join) {
      refused += joins || looks;
      joins = true;
      set += step == net_step::set_join;
    }
    if (step == net_step::look) {
      refused += looks;
      looks = true;
    }
    if (step == net_step::leave) ends = true;
    if (step == net_step::rest) rests = true;
  }
  void end(net_trouble why) { joins = ends = false, follow(rules.ended(why)); }
  void rest_over() { rests = false, follow(rules.rested()); }
  void look_over() { looks = false, ++looked, follow(rules.looked()); }
};

void a_new_network_waits_for_the_end_of_the_try_before_it() {
  radio r;
  r.follow(r.rules.started(true));
  r.look_over();
  check(r.joins, "a kept network is joined at the start, after a look");
  r.follow(r.rules.given());
  check(r.ends && r.set == 0, "the try before it is ended first");
  r.end(net_trouble::other);
  check(r.set == 1 && r.joins && !r.rests, "the new network is set when the radio is idle, with no pause");
  r.follow(r.rules.joined());
  check(r.rules.is_joined() && r.refused == 0, "and it is joined");
}

void a_lost_try_is_followed_by_a_growing_pause() {
  radio r;
  r.follow(r.rules.started(true));
  r.look_over();
  constexpr std::array pauses{1, 2, 5, 15, 30, 60, 60};
  for (const int pause : pauses) {
    r.end(net_trouble::not_found);
    check(!r.joins && r.rests && r.rules.rest_s() == pause, "the radio rests, longer each time");
    r.rest_over();
    check(r.looks && !r.joins, "then it looks");
    r.look_over();
    check(r.joins, "and then tries again");
  }
  check(r.rules.trouble() == net_trouble::not_found, "the reason is told");
  r.follow(r.rules.joined());
  check(r.rules.trouble() == net_trouble::none, "and forgotten once it is joined");
  r.end(net_trouble::other);
  check(r.rules.rest_s() == pauses.front(), "a link that is lost is tried again soon");
}

void a_look_comes_before_a_try() {
  radio r;
  r.follow(r.rules.started(true));
  r.look_over();
  r.follow(r.rules.asked_to_look());
  check(r.ends && !r.looks, "the try ends first");
  r.end(net_trouble::other);
  check(r.looks && !r.joins, "then the radio looks");
  r.look_over();
  check(r.joins && r.refused == 0, "and tries again after it");
}

void a_look_waits_for_the_try_the_wearer_asked_for() {
  radio r;
  r.follow(r.rules.started(false));
  r.follow(r.rules.given());
  r.follow(r.rules.asked_to_look());
  check(!r.ends && !r.looks && r.joins, "the try goes on");
  r.follow(r.rules.joined());
  check(r.rules.is_joined() && r.looks, "the radio looks once it is joined");
  r.look_over();
  r.follow(r.rules.given());
  r.end(net_trouble::other);
  r.follow(r.rules.asked_to_look());
  r.end(net_trouble::refused);
  check(r.looks && !r.rests, "or at once when it failed");
}

void a_look_keeps_the_link() {
  radio r;
  r.follow(r.rules.started(true));
  r.look_over();
  r.follow(r.rules.joined());
  r.follow(r.rules.asked_to_look());
  check(r.looks && !r.ends, "a joined network stays while the radio looks");
  r.follow(r.rules.given());
  check(!r.ends, "a network given meanwhile waits for the look");
  r.look_over();
  check(r.ends, "and then takes the place of the one before");
}

void a_network_taken_back_is_not_joined() {
  radio r;
  r.follow(r.rules.started(false));
  r.follow(r.rules.asked_to_look());
  r.follow(r.rules.given());
  r.rules.took_back();
  r.rules.knows(false);
  r.look_over();
  check(!r.joins, "a network forgotten during a look is not joined after it");
}

void a_network_given_up_is_left() {
  radio r;
  r.follow(r.rules.started(true));
  r.look_over();
  r.follow(r.rules.joined());
  r.rules.knows(false);
  r.follow(r.rules.gave_up());
  check(r.ends, "the link ends");
  r.end(net_trouble::other);
  check(!r.joins && !r.looks && !r.rests, "and with none left nothing is tried");
}

void with_no_network_nothing_is_tried() {
  radio r;
  r.follow(r.rules.started(false));
  check(!r.joins, "no network is kept");
  r.follow(r.rules.asked_to_look());
  check(r.looks, "the radio can look all the same");
  r.look_over();
  check(!r.joins, "and joins nothing");
}

// Any order of what can happen: the radio is never asked for what it refuses, and it never stops for good.
void nothing_is_refused_in_any_order() {
  std::mt19937 dice{2026};
  radio r;
  r.follow(r.rules.started(true));
  constexpr int rounds = 200'000;
  for (int round = 0; round < rounds; ++round) {
    switch (dice() % 8) {
      case 0: r.follow(r.rules.given()); break;
      case 1: r.follow(r.rules.asked_to_look()); break;
      case 2: if (r.joins) r.end(net_trouble::not_found); break;
      case 3: if (r.ends) r.end(net_trouble::other); break;
      case 4: if (r.rests) r.rest_over(); break;
      case 5: if (r.looks) r.look_over(); break;
      case 6: r.follow(r.rules.gave_up()); break;
      default: if (r.joins && !r.ends) r.follow(r.rules.joined()); break;
    }
    check(r.refused == 0, "the radio is asked for nothing it refuses");
    check(r.joins || r.looks || r.rests, "something always goes on");
  }
  check(r.set > 1000 && r.looked > 1000, "the wishes are served");
}

static_assert(board::trouble_of(board::net_reason::no_network) == net_trouble::not_found);
static_assert(board::trouble_of(board::net_reason::keys_not_agreed) == net_trouble::refused);
static_assert(board::trouble_of(8) == net_trouble::other);  // the link was left

}  // namespace

int main() {
  a_new_network_waits_for_the_end_of_the_try_before_it();
  a_lost_try_is_followed_by_a_growing_pause();
  a_look_comes_before_a_try();
  a_look_waits_for_the_try_the_wearer_asked_for();
  a_look_keeps_the_link();
  with_no_network_nothing_is_tried();
  a_network_given_up_is_left();
  a_network_taken_back_is_not_joined();
  nothing_is_refused_in_any_order();
  std::puts("ok");
  return 0;
}
