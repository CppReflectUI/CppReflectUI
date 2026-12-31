// A desk check of the guidance: the requests it makes and what the wearer sees, with a clock of its own. The
// places are in the open sea.
#include "../guidance.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <optional>
#include <random>
#include <source_location>
#include <vector>

namespace {

using namespace std::chrono_literals;
using watch::answer;
using watch::ground_place;
using watch::guidance;
using watch::travel;

int wrong = 0;
void expect(bool holds, const std::source_location& at = std::source_location::current()) {
  if (holds) return;
  ++wrong;
  std::printf("%s, line %d\n", at.function_name(), static_cast<int>(at.line()));
}

// About 1.1 m of latitude for each ten millionths.
constexpr ground_place sea(int metres_north, int metres_east = 0) {
  return {-16'800'000 + metres_north * 9, 100'000'000 + metres_east * 9};
}
constexpr ground_place start = sea(0), goal = sea(1000), aside = sea(300, 200);
constexpr ground_place line[]       = {sea(0), sea(500), sea(1000)};
constexpr ground_place other_line[] = {sea(300, 200), sea(1000, 200), sea(1000)};
constexpr watch::route_turn turns[] = {{.at = 1, .kind = watch::turn_kind::left}};

// A guide with its clock. It is large, so each check makes the one there is anew.
struct watched {
  watch::guide guide{};
  watch::guide::moment now{1h};

  std::optional<watch::route_request> asks() { return guide.take_request(now); }
  void stands(ground_place at) { guide.stands_at(at, now); }
  void comes(answer a) {
    if (a == answer::a_route)
      guide.answered(a, now, line, turns, 720s);
    else
      guide.answered(a, now);
  }
  void goes_on() { guide.go_on(now); }
  bool is(guidance g) const { return guide.status(now) == g; }
  // The time goes on by seconds, and the wearer stands at a place each second.
  void stays(ground_place at, std::chrono::seconds how_long) {
    for (auto s = 0s; s < how_long; ++s) now += 1s, stands(at);
  }
};
std::optional<watched> made;
watched& anew() { return made.emplace(); }
watched& on_its_way() {
  watched& w = anew();
  w.stands(start);
  w.guide.go(goal, travel::on_foot);
  expect(w.asks().has_value());
  w.comes(answer::a_route);
  expect(w.is(guidance::on_the_way));
  return w;
}

void a_route_is_asked_for_and_followed() {
  watched& w = anew();
  expect(w.is(guidance::none) && !w.asks());
  w.guide.go(goal, travel::by_bike);
  expect(w.is(guidance::no_place) && !w.asks());
  w.stands(start);
  expect(w.is(guidance::asking));
  const auto asked = w.asks();
  expect(asked && asked->from == start && asked->to == goal && asked->how == travel::by_bike);
  w.now += 1h;
  w.stands(start);
  expect(!w.asks());  // one at a time, however long it takes
  w.comes(answer::a_route);
  expect(w.is(guidance::on_the_way) && w.guide.way().held());
  expect(w.guide.progress().next != nullptr);
  w.stands(sea(200));
  w.stands(sea(400));
  expect(
    w.guide.progress().to_next > watch::metres{90} &&
    w.guide.progress().to_next < watch::metres{110}
  );
  for (int m = 400; m <= 1000; m += 20) w.now += 1s, w.stands(sea(m));
  expect(w.is(guidance::there) && !w.asks());
  w.now += 1h;
  expect(w.is(guidance::there));
  w.stands(start);
  expect(w.is(guidance::there));  // there is the end, until the wearer goes on
  w.guide.end();
  expect(w.is(guidance::none) && !w.guide.way().held());
}

void a_place_grows_old() {
  watched& w = on_its_way();
  w.now += watch::a_place_holds;
  expect(w.is(guidance::on_the_way));
  w.now += 1s;
  expect(w.is(guidance::no_place));
  w.guide.go(aside, travel::on_foot);
  expect(!w.asks());
  w.stands(start);
  expect(w.asks().has_value());
}

void without_a_fix_the_route_starts_at_the_kept_place() {
  watched& w = anew();
  w.guide.go(goal, travel::on_foot);
  expect(w.is(guidance::no_place) && !w.asks());
  expect(w.guide.was_at(start) && !w.guide.was_at(start));  // it says when the place is another
  expect(w.is(guidance::asking));
  const auto asked = w.asks();
  expect(asked && asked->from == start && asked->to == goal);
  w.comes(answer::nothing);
  expect(w.is(guidance::no_connection));
  w.now += watch::first_try_again;
  expect(w.asks().has_value());
  w.comes(answer::a_route);
  expect(w.is(guidance::from_the_last_place) && w.guide.way().held());
  expect(
    w.guide.progress().next == nullptr && !w.asks()
  );  // nothing is followed, and nothing asked for
  expect(w.guide.progress().done == watch::metres{0});
  w.stands(sea(200));
  expect(w.is(guidance::on_the_way) && w.guide.progress().next != nullptr);
  w.now += watch::a_place_holds + 1s;
  expect(w.is(guidance::from_the_last_place));  // the fix is lost, the way stays
  expect(w.guide.was_at(std::nullopt));
  expect(w.is(guidance::no_place));
}

void a_fresh_place_beats_the_kept_one() {
  watched& w = anew();
  w.guide.was_at(aside);
  w.stands(start);
  w.guide.go(goal, travel::on_foot);
  const auto asked = w.asks();
  expect(asked && asked->from == start);
  w.comes(answer::a_route);
  expect(w.is(guidance::on_the_way));
  w.now += watch::a_place_holds + 1s;
  w.guide.go(goal, travel::by_bike);
  const auto later = w.asks();
  expect(later && later->from == aside && later->how == travel::by_bike);  // the fix grew old
}

void no_answer_is_asked_again() {
  watched& w = anew();
  w.stands(start);
  w.guide.go(goal, travel::on_foot);
  for (const auto wait : {5s, 10s, 20s, 40s, 60s, 60s}) {
    expect(w.asks().has_value());
    w.comes(answer::nothing);
    expect(w.is(guidance::no_connection));
    w.stays(start, wait - 1s);
    expect(!w.asks());
    w.stays(start, 1s);
  }
  // Another wish of the wearer does not wait for that.
  expect(w.asks().has_value());
  w.comes(answer::nothing);
  w.stays(start, 2s);
  w.guide.go(aside, travel::on_foot);
  expect(w.is(guidance::asking) && w.asks().has_value());
}

void a_refusal_is_the_end() {
  watched& w = anew();
  w.stands(start);
  w.guide.go(goal, travel::on_foot);
  expect(w.asks().has_value());
  w.comes(answer::no_route);
  expect(w.is(guidance::no_way));
  w.stays(start, 1h);
  expect(w.is(guidance::no_way) && !w.asks());
  w.guide.go(goal, travel::by_bike);
  expect(w.is(guidance::asking) && w.asks().has_value());
  // A line of one point is no route the watch can hold.
  w.guide.answered(answer::a_route, w.now, std::span{line}.first(1), {}, 1s);
  expect(w.is(guidance::no_way));
}

void an_answer_to_an_old_wish_is_dropped() {
  watched& w = anew();
  w.stands(start);
  w.guide.go(aside, travel::on_foot);
  expect(w.asks().has_value());
  w.guide.go(goal, travel::on_foot);
  expect(!w.asks());
  w.comes(answer::a_route);
  expect(w.is(guidance::asking) && !w.guide.way().held());
  expect(!w.asks());  // not within two seconds of the one before
  w.stays(start, watch::between_requests);
  const auto asked = w.asks();
  expect(asked && asked->to == goal);
  w.guide.end();
  w.comes(answer::a_route);
  expect(w.is(guidance::none) && !w.guide.way().held() && !w.asks());
}

void off_the_way_it_asks_anew() {
  watched& w = on_its_way();
  w.stays(aside, 3s);  // three places away from the way are off it, and the wait counts from there
  for (const auto wait : {15s, 30s, 60s, 120s, 240s, 480s, 480s}) {
    expect(w.is(guidance::off_the_way));
    w.stays(aside, wait - 1s);
    expect(!w.asks());
    w.stays(aside, 1s);
    expect(w.asks().has_value());
    w.comes(answer::a_route);  // that does not come near the wearer
  }
}

void back_on_the_way_it_does_not_ask() {
  watched& w = on_its_way();
  w.stays(sea(100), 2s);
  w.stays(aside, 60s);
  w.stays(sea(120), 2s);
  expect(w.is(guidance::on_the_way) && !w.asks());
  // The same with the request under way: its answer is not taken.
  w.stays(aside, 60s);
  expect(w.asks().has_value());
  w.stays(sea(140), 2s);
  const int done = w.guide.progress().done.value;
  w.guide.answered(answer::a_route, w.now, other_line, {}, 720s);
  expect(w.is(guidance::on_the_way) && w.guide.progress().done.value == done);
  // The time off the way counts anew each time.
  w.stays(aside, 12s);
  w.stays(sea(160), 2s);
  w.stays(aside, 12s);
  expect(w.is(guidance::off_the_way) && !w.asks());
  // A service that knows no other way takes the old one from nobody.
  w.stays(aside, 60s);
  expect(w.asks().has_value());
  w.comes(answer::no_route);
  expect(w.is(guidance::off_the_way) && w.guide.way().held());
}

void a_pause_asks_for_nothing_and_keeps_the_way() {
  watched& w = on_its_way();
  w.stands(sea(200));
  const watch::metres left = w.guide.progress().left;
  w.guide.pause();
  expect(w.is(guidance::paused) && w.guide.way().held());
  w.stays(aside, 600s);  // far off the way, for longer than it takes to ask anew
  expect(w.is(guidance::paused) && !w.asks() && w.guide.progress().left == left);
  w.stands(sea(400));
  w.goes_on();
  expect(w.is(guidance::on_the_way) && w.guide.progress().left < left);
}

// The time off the way counts from when the guidance goes on, not from before the pause.
void after_a_pause_off_the_way_it_waits_before_it_asks() {
  watched& w = on_its_way();
  w.stays(aside, 10s);
  expect(w.is(guidance::off_the_way) && !w.asks());
  w.guide.pause();
  w.stays(aside, 60s);
  w.goes_on();
  w.stays(aside, watch::first_asks_anew - 1s);
  expect(!w.asks());
  w.stays(aside, 2s);
  expect(w.asks().has_value());
}

void a_pause_waits_with_the_first_request_and_takes_its_answer() {
  watched& w = anew();
  w.stands(start);
  w.guide.go(goal, travel::on_foot);
  w.guide.pause();
  expect(!w.asks());
  w.goes_on();
  expect(w.asks().has_value());
  w.guide.pause();
  w.comes(answer::a_route);
  expect(w.is(guidance::paused) && w.guide.way().held());
  w.goes_on();
  expect(w.is(guidance::on_the_way));
}

void a_new_goal_and_the_end_are_no_pause() {
  watched& w = on_its_way();
  w.guide.pause();
  w.guide.go(aside, travel::on_foot);
  expect(!w.is(guidance::paused));
  w.guide.pause();
  w.guide.end();
  expect(w.is(guidance::none));
  // A place that grew old during the pause leads nowhere.
  watched& late = on_its_way();
  late.guide.pause();
  late.now += 1h;
  late.goes_on();
  expect(late.is(guidance::no_place));
}

void another_way_starts_anew() {
  watched& w = on_its_way();
  for (int m = 0; m <= 600; m += 100) w.now += 1s, w.stands(sea(m));
  w.stays(aside, 60s);
  expect(w.asks().has_value());
  w.comes(answer::nothing);
  expect(w.is(guidance::off_the_way));  // the way there was is still shown
  w.stays(aside, 5s);
  expect(w.asks().has_value());
  w.guide.answered(answer::a_route, w.now, other_line, {}, 720s);
  expect(w.is(guidance::on_the_way) && w.guide.progress().done < watch::metres{10});
  // The first wait after an answer that was none is short again, and so is the one off the way.
  w.stays(start, 3s + watch::first_asks_anew);
  expect(w.asks().has_value());
  w.comes(answer::nothing);
  w.stays(start, watch::first_try_again);
  expect(w.asks().has_value());
  // A service that takes long is not asked twice, nor is the next wait longer for it.
  w.stays(start, 600s);
  w.comes(answer::a_route);
  expect(w.is(guidance::on_the_way));
}

void a_slow_answer_makes_no_wait_longer() {
  watched& w = on_its_way();
  w.stays(aside, 3s + 15s);
  expect(w.asks().has_value());
  w.stays(aside, 600s);
  w.comes(answer::a_route);
  w.stays(aside, 30s);
  expect(w.asks().has_value());
}

void a_way_too_long_leaves_nothing_behind() {
  watched& w = on_its_way();
  w.stays(aside, 60s);
  expect(w.asks().has_value() && w.guide.progress().next != nullptr);
  w.guide.answered(answer::a_route, w.now, std::span{line}.first(1), {}, 1s);
  expect(w.is(guidance::no_way) && w.guide.progress().next == nullptr);
}

// Any order of wishes, places, answers and waits.
class walk {
 public:
  explicit walk(unsigned seed) : chance_(seed) {}

  void step() {
    switch (pick(10)) {
      case 0:
        w_.guide.go(pick(2) == 0 ? goal : aside, travel::on_foot), wants_ = true, paused_ = false;
        break;
      case 1:
        if (pick(4) == 0) w_.guide.end(), wants_ = false, paused_ = false;
        break;
      case 2:
        if (asked_) w_.comes(static_cast<answer>(pick(3))), asked_ = false;
        break;
      case 3:
        w_.now += std::chrono::seconds{pick(90)};
        break;
      case 4:
        paused_ = !paused_;
        paused_ ? w_.guide.pause() : w_.goes_on();
        break;
      case 5:
        keeps_ = pick(3) != 0;
        w_.guide.was_at(keeps_ ? std::optional{sea(pick(1000))} : std::nullopt);
        break;
      default:
        w_.now += 1s, stands();
    }
    ask();
    check();
  }

  bool asks_in_the_end() {
    w_.guide.go(goal, travel::on_foot);
    if (asked_) w_.comes(answer::nothing);
    w_.stays(start, watch::between_requests);
    return w_.asks().has_value();
  }

 private:
  int pick(int of) { return std::uniform_int_distribution{0, of - 1}(chance_); }
  void stands() {
    last_place_ = w_.now;
    w_.stands(pick(3) == 0 ? aside : sea(pick(1000)));
  }
  void ask() {
    if (!w_.asks()) return;
    expect(!asked_ && wants_ && !paused_);
    expect(!last_request_ || w_.now - *last_request_ >= watch::between_requests);
    expect(keeps_ || (last_place_ && w_.now - *last_place_ <= watch::a_place_holds));
    asked_ = true, last_request_ = w_.now;
  }
  void check() {
    const guidance status = w_.guide.status(w_.now);
    expect((status == guidance::none) == !wants_);
    expect((status == guidance::paused) == (wants_ && paused_));
    const bool follows = status == guidance::on_the_way || status == guidance::off_the_way ||
                         status == guidance::there || status == guidance::from_the_last_place;
    expect(!follows || w_.guide.way().held());
    expect(status != guidance::from_the_last_place || keeps_);
    expect(status != guidance::no_place || !keeps_);
    expect(wants_ || !w_.guide.way().held());
    const auto* next = w_.guide.progress().next;
    const auto held  = w_.guide.way().turns();
    expect(next == nullptr || (next >= held.data() && next < held.data() + held.size()));
  }

  std::mt19937 chance_;
  watched& w_  = anew();
  bool wants_  = false;
  bool paused_ = false;
  bool asked_  = false;
  bool keeps_  = false;
  std::optional<watch::guide::moment> last_request_{}, last_place_{};
};

void any_order_keeps_the_rules() {
  constexpr unsigned walks = 300;
  constexpr int steps      = 400;
  for (unsigned seed = 0; seed < walks; ++seed) {
    walk w{seed};
    for (int i = 0; i < steps; ++i) w.step();
    expect(w.asks_in_the_end());
  }
}

}  // namespace

int main() {
  for (const auto check :
       {a_route_is_asked_for_and_followed,
        a_place_grows_old,
        without_a_fix_the_route_starts_at_the_kept_place,
        a_fresh_place_beats_the_kept_one,
        no_answer_is_asked_again,
        a_refusal_is_the_end,
        an_answer_to_an_old_wish_is_dropped,
        off_the_way_it_asks_anew,
        back_on_the_way_it_does_not_ask,
        another_way_starts_anew,
        a_pause_asks_for_nothing_and_keeps_the_way,
        after_a_pause_off_the_way_it_waits_before_it_asks,
        a_pause_waits_with_the_first_request_and_takes_its_answer,
        a_new_goal_and_the_end_are_no_pause,
        a_slow_answer_makes_no_wait_longer,
        a_way_too_long_leaves_nothing_behind,
        any_order_keeps_the_rules})
    check();
  std::puts(wrong == 0 ? "ok" : "wrong");
  return wrong == 0 ? 0 : 1;
}
