// A desk check of the way along a route. The routes are drawn in metres around the observatory at
// Greenwich, and the wearer walks them with and without the error of a receiver.
#include "../route.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <numbers>
#include <random>
#include <source_location>
#include <string_view>
#include <vector>

namespace {

using watch::ground_place;
using watch::route_progress;
using watch::route_turn;
using watch::turn_kind;
using watch::wearer_is;

struct spot {
  double east;
  double north;
};

constexpr double millionths_a_metre = 180.0e6 / (std::numbers::pi * 6'371'000.0);

ground_place at(spot s, ground_place origin = {51'477'900, -1'500}) {
  const double shrinks = std::cos(origin.latitude * 1.0e-6 * std::numbers::pi / 180.0);
  return {
    static_cast<std::int32_t>(origin.latitude + std::lround(s.north * millionths_a_metre)),
    static_cast<std::int32_t>(origin.longitude + std::lround(s.east * millionths_a_metre / shrinks))
  };
}

// The routes are large: one of each kind, made again by each check.
watch::route way;

int wrong = 0;

void expect(bool holds, const std::source_location& at = std::source_location::current()) {
  if (holds) return;
  ++wrong;
  std::printf("%s, line %d\n", at.function_name(), static_cast<int>(at.line()));
}

bool draw(const std::vector<spot>& corners, const std::vector<route_turn>& turns = {}) {
  std::vector<ground_place> line;
  for (const spot& s : corners) line.push_back(at(s));
  return way.take(line, turns, std::chrono::seconds{1000});
}

bool near(watch::metres is, int should, int within = 2) {
  return std::abs(is.value - should) <= within;
}

// Walks from one spot to another in steps of about 5 m, with an error of up to `error` metres each way.
route_progress walk(
  watch::route_follower& f, spot from, spot to, std::minstd_rand* dice = nullptr, int error = 0
) {
  const double length = std::hypot(to.east - from.east, to.north - from.north);
  const int steps     = static_cast<int>(length / 5.0) + 1;
  route_progress last;
  for (int i = 0; i <= steps; ++i) {
    const double t   = static_cast<double>(i) / steps;
    const auto shift = [&] {
      return dice == nullptr ? 0.0
                             : static_cast<double>((*dice)() % 1000) / 999.0 * 2 * error - error;
    };
    last = f.follow(
      way,
      at(
        {from.east + (to.east - from.east) * t + shift(),
         from.north + (to.north - from.north) * t + shift()}
      )
    );
  }
  return last;
}

// 300 m north into KING STREET, then 400 m east.
void the_turn_comes_nearer() {
  expect(draw(
    {{0, 0}, {0, 300}, {400, 300}},
    {{1, turn_kind::right, "KING STREET"}, {2, turn_kind::arrive, ""}}
  ));
  watch::route_follower f;
  auto now = f.follow(way, at({3, 150}));
  expect(now.where == wearer_is::on_the_route);
  expect(near(now.aside, 3));
  expect(now.next != nullptr);
  expect(std::string_view{now.next->street} == "KING STREET");
  expect(near(now.to_next, 150));
  expect(near(now.done, 150));
  expect(near(now.left, 550));
  expect(std::abs(now.time_left.count() - 786) <= 3);  // 550 of 700 m at the pace of the plan
  now = walk(f, {0, 150}, {0, 300});
  now = walk(f, {0, 300}, {50, 300});
  expect(now.next != nullptr);
  expect(now.next->kind == turn_kind::arrive);
  expect(near(now.to_next, 350));
  now = walk(f, {50, 300}, {400, 300});
  expect(now.where == wearer_is::there);
  expect(near(now.left, 0));
  expect(now.next == nullptr);
  // Past the end the wearer is still there.
  expect(walk(f, {400, 300}, {500, 300}).where == wearer_is::there);
}

void a_route_that_does_not_fit_is_refused() {
  expect(!draw({}));
  expect(!way.held());
  expect(!draw({{0, 0}}));
  const std::vector<ground_place> long_line(watch::most_route_points + 1);
  expect(draw({{0, 0}, {0, 100}}));
  expect(!way.take(long_line, {}, {}));
  expect(!way.held());
  expect(!draw({{0, 0}, {0, 100}}, {{2, turn_kind::left, ""}}));
  expect(!draw({{0, 0}, {0, 9}, {0, 100}}, {{2, turn_kind::left, ""}, {1, turn_kind::left, ""}}));
  watch::route_follower f;
  expect(f.follow(way, at({0, 0})).where == wearer_is::off_the_route);
  // The most that fits, and points that lie on each other.
  const std::vector<ground_place> same(watch::most_route_points, at({0, 0}));
  const std::vector<route_turn> turns(watch::most_route_turns);
  expect(way.take(same, turns, {}));
  expect(way.length() <= 0);
  expect(f.follow(way, at({0, 0})).where == wearer_is::on_the_route);
}

// The way back lies on the way there.
void out_and_back_is_not_cut_short() {
  expect(draw({{0, 0}, {0, 500}, {0, 0}}));
  std::minstd_rand dice{7};
  for (const int error : {0, 8}) {
    watch::route_follower f;
    auto now = walk(f, {0, 0}, {0, 250}, &dice, error);
    expect(near(now.done, 250, 20));
    now = walk(f, {0, 250}, {0, 500}, &dice, error);
    expect(now.where == wearer_is::on_the_route);
    expect(near(now.done, 500, 25));
    now = walk(f, {0, 500}, {0, 250}, &dice, error);
    expect(near(now.done, 750, 25));
    expect(walk(f, {0, 250}, {0, 0}, &dice, error).where == wearer_is::there);
  }
}

// A figure that crosses itself: at the crossing the wearer is on the part that is being walked.
void a_crossing_is_not_a_short_cut() {
  expect(draw({{0, 0}, {200, 0}, {200, 100}, {100, 100}, {100, -100}}));
  std::minstd_rand dice{11};
  watch::route_follower f;
  auto now = walk(f, {0, 0}, {100, 0}, &dice, 8);
  expect(near(now.done, 100, 20));
  now = walk(f, {100, 0}, {200, 0}, &dice, 8);
  expect(near(now.done, 200, 20));
}

// A round ends where it began: the start is not the end, and the end is not the start.
void a_round_is_walked_once() {
  expect(draw({{0, 0}, {0, 400}, {400, 400}, {400, 0}, {0, 0}}));
  watch::route_follower f;
  auto now = f.follow(way, at({0, 0}));
  expect(now.where == wearer_is::on_the_route);
  expect(near(now.done, 0));
  walk(f, {0, 0}, {0, 400});
  walk(f, {0, 400}, {400, 400});
  walk(f, {400, 400}, {400, 0});
  now = walk(f, {400, 0}, {60, 0});
  expect(near(now.left, 60));
  // Lost shortly before the end and found again there.
  expect(walk(f, {60, 0}, {60, 100}).where == wearer_is::off_the_route);
  now = walk(f, {60, 100}, {10, 0});
  expect(now.where != wearer_is::off_the_route);
  expect(near(now.left, 10, 25));
}

void the_way_is_lost_and_found() {
  expect(draw({{0, 0}, {0, 1000}, {1000, 1000}}));
  watch::route_follower f;
  // Before the route begins.
  auto now = f.follow(way, at({0, -200}));
  expect(now.where == wearer_is::off_the_route);
  expect(near(now.aside, 200));
  walk(f, {0, 0}, {0, 300});
  // One wild place is an error of the receiver, three are a wrong turn.
  expect(f.follow(way, at({200, 300})).where == wearer_is::on_the_route);
  expect(near(f.follow(way, at({0, 305})).done, 305));
  now = walk(f, {0, 305}, {200, 305});
  expect(now.where == wearer_is::off_the_route);
  expect(near(now.aside, 200));
  // Between the two limits nothing changes.
  expect(walk(f, {200, 305}, {33, 305}).where == wearer_is::off_the_route);
  // The route is joined again much further on.
  now = f.follow(way, at({500, 1003}));
  expect(now.where == wearer_is::on_the_route);
  expect(near(now.done, 1500));
  // Also at the end of a long route that passes near its start.
  expect(draw({{0, 0}, {0, 4000}, {60, 4000}, {60, 0}}));
  now = watch::route_follower{}.follow(way, at({60, 10}));
  expect(now.where == wearer_is::on_the_route);
  expect(near(now.left, 10));
}

// The street beside the one that is walked is the way back, 1.4 km later on the route.
void one_wild_place_is_no_leap() {
  expect(draw({{0, 0}, {0, 1000}, {60, 1000}, {60, 0}}));
  watch::route_follower f;
  walk(f, {0, 0}, {0, 300});
  expect(near(f.follow(way, at({60, 300})).done, 300));
  expect(near(f.follow(way, at({0, 310})).done, 310));
}

// A few steps back change nothing. Further back the way is taken up again from there.
void the_way_is_walked_backwards() {
  expect(draw({{0, 0}, {0, 1000}}));
  watch::route_follower f;
  walk(f, {0, 0}, {0, 500});
  auto now = walk(f, {0, 500}, {0, 440});
  expect(now.where == wearer_is::on_the_route);
  expect(near(now.done, 500));
  now = walk(f, {0, 440}, {0, 300});
  expect(now.where == wearer_is::on_the_route);
  expect(near(now.done, 340, 40));
}

void the_end_is_reached_a_little_before_it() {
  expect(draw({{0, 0}, {0, 300}}));
  watch::route_follower f;
  expect(walk(f, {0, 0}, {0, 270}).where == wearer_is::on_the_route);
  expect(walk(f, {0, 270}, {0, 285}).where == wearer_is::there);
}

// Wherever the wearer walks: the way done never shrinks on the route, and what is said adds up.
void any_walk_adds_up() {
  expect(draw(
    {{0, 0}, {0, 300}, {50, 300}, {50, 0}, {300, 0}, {300, 300}, {0, 300}, {-200, 100}},
    {{1, turn_kind::right, ""}, {4, turn_kind::left, ""}, {7, turn_kind::arrive, ""}}
  ));
  std::minstd_rand dice{3};
  for (int walks = 0; walks < 200; ++walks) {
    watch::route_follower f;
    spot here{static_cast<double>(dice() % 500) - 200, static_cast<double>(dice() % 500) - 100};
    route_progress before;
    for (int i = 0; i < 400; ++i) {
      here.east += static_cast<double>(dice() % 31) - 15;
      here.north += static_cast<double>(dice() % 31) - 15;
      const auto now = f.follow(way, at(here));
      expect(near({now.done.value + now.left.value}, static_cast<int>(std::lround(way.length()))));
      expect(now.left.value >= 0);
      expect(now.to_next.value >= 0);
      expect(now.to_next.value <= now.left.value + 1);
      const bool stayed =
        before.where != wearer_is::off_the_route && now.where != wearer_is::off_the_route;
      expect(!(stayed && now.done < before.done));
      expect(!(before.where == wearer_is::there && now.where != wearer_is::there));
      before = now;
    }
  }
}

// Where the longitude jumps from 180 to -180 degrees, and far from the equator, a metre is a metre.
void the_line_of_the_date_is_no_wall() {
  const ground_place edge{-16'800'000, 179'999'900};
  ground_place over = at({200, 0}, edge);
  expect(over.longitude > 180'000'000);
  over.longitude -= 360'000'000;
  expect(way.take(std::vector{edge, over}, {}, {}));
  expect(std::abs(way.length() - 200) <= 1);
  expect(way.take(std::vector{over, edge}, {}, {}));
  expect(std::abs(way.length() - 200) <= 1);
  const ground_place north{78'220'000, 15'650'000};
  expect(way.take(std::vector{north, at({300, 400}, north)}, {}, {}));
  expect(std::abs(way.length() - 500) <= 2);
}

}  // namespace

int main() {
  the_turn_comes_nearer();
  a_route_that_does_not_fit_is_refused();
  out_and_back_is_not_cut_short();
  a_crossing_is_not_a_short_cut();
  a_round_is_walked_once();
  the_way_is_lost_and_found();
  one_wild_place_is_no_leap();
  the_way_is_walked_backwards();
  the_end_is_reached_a_little_before_it();
  any_walk_adds_up();
  the_line_of_the_date_is_no_wall();
  return wrong == 0 ? 0 : 1;
}
