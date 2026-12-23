// editor-check: skip, the test names the internals of two fingers, which the stubs do not declare
// What two fingers do, in whole numbers (crui/detail/pinch.hpp): a root, the direction of a line, a size
// that keeps the part a step leaves, and the place of a point that turns and grows about the fingers.
#include <crui/detail/pinch.hpp>

#include "check.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <numbers>

namespace {

using crui::point;
namespace detail = crui::detail;

constexpr std::int32_t parts = detail::step_parts;
constexpr std::int32_t same_size = LV_SCALE_NONE;

static_assert(detail::whole_root(0) == 0 && detail::whole_root(1) == 1 && detail::whole_root(3) == 1);
static_assert(detail::whole_root(4) == 2 && detail::whole_root(99) == 9 && detail::whole_root(100) == 10);
static_assert(detail::whole_root(std::uint64_t{4000000000} * 4000000000) == 4000000000);

static_assert(detail::nearest(383, parts) == 1 && detail::nearest(384, parts) == 2);
static_assert(detail::nearest(-383, parts) == -1 && detail::nearest(-384, parts) == -2);
static_assert(detail::nearest(1, 2) == 1 && detail::nearest(-1, 2) == -1);  // a half goes away from nothing

// A direction grows clockwise on a screen, where y points down.
static_assert(detail::tenths_of({1, 0}) == 0 && detail::tenths_of({0, 1}) == 900);
static_assert(detail::tenths_of({-1, 0}) == 1800 && detail::tenths_of({0, -1}) == 2700);
static_assert(detail::tenths_of({7, 7}) == 450 && detail::tenths_of({-7, 7}) == 1350);
static_assert(detail::tenths_of({-7, -7}) == 2250 && detail::tenths_of({7, -7}) == 3150);
static_assert(detail::tenths_of({0, 0}) == 0);  // no line: no direction

// The short way round.
static_assert(detail::turn_between(100, 300) == 200 && detail::turn_between(300, 100) == -200);
static_assert(detail::turn_between(3500, 100) == 200 && detail::turn_between(100, 3500) == -200);
static_assert(detail::turn_between(0, 1800) == 1800 && detail::turn_between(1800, 0) == 1800);

// Twice as far apart is twice the size, and a limit keeps no part.
static_assert(detail::sized({same_size, 0}, 80 * parts, 40 * parts, 1, 4096).number == 2 * same_size);
static_assert(detail::sized({same_size, 0}, 41 * parts, 40 * parts, 1, 4096).number == same_size + 6);  // 262.4
static_assert(detail::sized({same_size, 0}, 41 * parts, 40 * parts, 1, 4096).part == 2 * detail::scale_parts / 5);
static_assert(detail::sized({same_size, 0}, 80 * parts, 40 * parts, 1, 400).number == 400);
static_assert(detail::sized({same_size, 100}, 80 * parts, 40 * parts, 1, 400).part == 0);
static_assert(detail::sized({same_size, 0}, 10 * parts, 40 * parts, 100, 4096).number == 100);
static_assert(detail::sized({same_size, 7}, 40 * parts, 0, 1, 4096).number == same_size);  // fingers on one point size nothing

// A heading in whole degrees gets the whole degrees of a turn; the tenths wait for the next step.
static_assert(detail::turned_by(27, 10).number == 2 && detail::turned_by(27, 10).part == 7);
static_assert(detail::turned_by(-27, 10).number == -2 && detail::turned_by(-27, 10).part == -7);
static_assert(detail::turned_by(27, 1).number == 27 && detail::turned_by(27, 1).part == 0);

static_assert(detail::middle_of({point{10, 20}, point{31, 20}}).x == 20 * parts + parts / 2);
static_assert(detail::farthest({point{0, 0}, point{50, 50}}, {point{3, -4}, point{50, 62}}) == 12);
static_assert(detail::farthest({point{0, 0}, point{50, 50}}, {point{0, 30}, point{51, 50}}) == 30);  // the first counts
static_assert(detail::farthest({point{7, 7}, point{50, 50}}, {point{7, 7}, point{50, 50}}) == 0);

// A length is in parts of a pixel, and a slope of one is 45 degrees.
static_assert(detail::long_in_parts({3, 4}) == 5 * parts && detail::long_in_parts({0, -7}) == 7 * parts);
static_assert(detail::tenths_of_slope(32768) == 450 * parts && detail::tenths_of_slope(0) == 0);

// A size at a limit keeps no part, and one that only reaches the limit keeps its own.
static_assert(detail::sized({same_size, 100}, 10 * parts, 40 * parts, 100, 4096).part == 0);
static_assert(detail::sized({same_size, 0}, 41 * parts, 40 * parts, 1, same_size + 6).part == 2 * detail::scale_parts / 5);
static_assert(detail::sized({same_size, 0}, 41 * parts, 40 * parts, same_size + 6, 4096).part == 2 * detail::scale_parts / 5);

// What nobody filled in says nothing: no way, no part, no heading, a size of one between the limits of one.
static_assert(detail::way{}.x == 0 && detail::way{}.y == 0);
static_assert(detail::exact_place{}.x == 0 && detail::exact_place{}.y == 0);
static_assert(detail::stepped{}.number == 0 && detail::stepped{}.part == 0);
static_assert(detail::pair_base{}.heading == 0 && detail::pair_base{}.part_of_scale == 0);
static_assert(detail::pair_states{}.stands == 1 && detail::pair_states{}.scale == 1 && detail::pair_states{}.low == 1 &&
              detail::pair_states{}.high == 1 && detail::pair_states{}.tenths_a_number == 1);
static_assert(detail::pair_step{}.scale == 0 && detail::pair_step{}.turn == 0);

// The root is the largest whole number whose square is no more.
void a_root_is_the_whole_one() {
  constexpr std::uint64_t small_to = 70000;
  constexpr std::uint64_t large_from = std::uint64_t{1} << 61;
  constexpr std::uint64_t large_step = 0x9E3779B97F4A7C15ULL >> 8;  // far apart, and no pattern
  constexpr int large_count = 2000;
  bool right = true;
  for (std::uint64_t n = 0; n < small_to; ++n) {
    const std::uint64_t r = detail::whole_root(n);
    right = right && r * r <= n && n < (r + 1) * (r + 1);
  }
  std::uint64_t n = large_from;
  for (int i = 0; i < large_count; ++i, n += large_step) {
    const std::uint64_t r = detail::whole_root(n);
    right = right && r * r <= n && n - r * r <= 2 * r;
  }
  check(right);
}

// The direction of a way is the arc tangent, within the tenth of a degree that the bent line is off by and
// the half that rounding adds.
void a_direction_is_the_arc_tangent() {
  constexpr int reach = 240;
  constexpr int most_off = 2;  // tenths of a degree
  constexpr double tenths_a_radian = detail::half_turn / std::numbers::pi;
  int worst = 0;
  for (int y = -reach; y <= reach; ++y) {
    for (int x = -reach; x <= reach; ++x) {
      if (x == 0 && y == 0) continue;
      double exact = std::atan2(static_cast<double>(y), static_cast<double>(x)) * tenths_a_radian;
      if (exact < 0) exact += detail::full_turn;
      const int ours = detail::tenths_of({x, y});
      const int off = std::abs(detail::turn_between(static_cast<std::int32_t>(std::lround(exact)) % detail::full_turn, ours));
      worst = std::max(worst, off);
      check(ours >= 0 && ours < detail::full_turn);
    }
  }
  std::printf("a direction is off by at most %d tenths of a degree\n", worst);
  check(worst <= most_off);
}

// Many small steps give the size of one large step, because each keeps the part it leaves.
void small_steps_add_up() {
  constexpr std::int64_t from = 1000 * parts;
  constexpr std::int64_t to = 2000 * parts;
  constexpr std::int64_t step = 37;  // parts of a pixel: far below one count of the scale
  detail::stepped scale{same_size, 0};
  std::int64_t apart = from;
  while (apart < to) {
    const std::int64_t next = std::min(apart + step, to);
    scale = detail::sized(scale, next, apart, 1, 4096);
    apart = next;
  }
  check(std::abs(scale.number - 2 * same_size) <= 1);

  // A heading of whole degrees turned by a third of a degree at a time.
  constexpr int tenths_a_degree = 10;
  constexpr int rounds = 300;
  std::int32_t degrees = 0;
  std::int32_t part = 0;
  for (int i = 0; i < rounds; ++i) {
    const detail::stepped turn = detail::turned_by(part + 3, tenths_a_degree);
    degrees += turn.number;
    part = turn.part;
  }
  check(degrees == rounds * 3 / tenths_a_degree);
}

// A point of the thing grows away from the middle of the fingers, turns about it and goes with it.
void a_point_is_carried() {
  const detail::exact_place middle{120 * parts, 100 * parts};
  const detail::exact_place at{160 * parts, 120 * parts};
  const detail::exact_place twice = detail::carried(at, middle, middle, {}, 2 * same_size, same_size);
  check(twice.x == 200 * parts && twice.y == 140 * parts);
  const detail::exact_place half = detail::carried(at, middle, middle, {}, same_size / 2, same_size);
  check(half.x == 140 * parts && half.y == 110 * parts);

  // A quarter turn clockwise: the line that pointed right points down.
  const detail::spin quarter = detail::spin_between({40, 0}, {0, 40});
  const detail::exact_place turned = detail::carried(at, middle, middle, quarter, same_size, same_size);
  check(turned.x == 100 * parts && turned.y == 140 * parts);

  const detail::exact_place moved = detail::carried(at, middle, {middle.x + 15 * parts, middle.y - 7 * parts}, {}, same_size, same_size);
  check(moved.x == at.x + 15 * parts && moved.y == at.y - 7 * parts);

  // Fingers on one point turn nothing.
  const detail::spin none = detail::spin_between({0, 0}, {5, 5});
  check(none.along == 1 && none.across == 0 && none.length == 1);
}

// Two fingers that go the same way move the thing by that way, and change neither its size nor its heading.
void fingers_side_by_side_only_move() {
  const std::array before{point{100, 100}, point{140, 100}};
  const std::array now{point{115, 93}, point{155, 93}};
  const detail::pair_base base{.fingers = before, .heading = detail::tenths_of(detail::way_between(before[0], before[1]))};
  const detail::pair_states states{.sizes = true,
                                   .stands = same_size,
                                   .scale = same_size,
                                   .low = 64,
                                   .high = 1024,
                                   .turns = true,
                                   .tenths_a_number = 1,
                                   .own = {160 * parts, 120 * parts}};
  const detail::pair_step does = detail::pair_does(base, now, states);
  check(does.scale == 0 && does.turn == 0 && does.place.x == 15 && does.place.y == -7);
  check(does.then.fingers == now && does.then.part_of_place.x == 0 && does.then.part_of_place.y == 0);
}

// With no scale and no turn among the states, the size and the heading stay, and the thing goes with the
// middle of the fingers.
void a_drag_with_no_scale_keeps_the_size() {
  const std::array before{point{100, 100}, point{140, 100}};
  const std::array now{point{80, 90}, point{180, 150}};  // apart and turned
  const detail::pair_base base{.fingers = before, .heading = 0};
  const detail::pair_states states{.own = {160 * parts, 120 * parts}};
  const detail::pair_step does = detail::pair_does(base, now, states);
  check(does.scale == 0 && does.turn == 0);
  check(does.place.x == 10 && does.place.y == 20);  // the middle went from (120, 100) to (130, 120)
}

// What a step of the place leaves is a part of a pixel, and the next step gets it: a middle that goes half
// a pixel at a time takes the thing along.
void half_pixels_add_up() {
  constexpr int rounds = 40;
  std::array fingers{point{100, 100}, point{140, 100}};
  detail::pair_base base{.fingers = fingers, .heading = 0};
  detail::pair_states states{.own = {160 * parts, 120 * parts}};
  std::int32_t gone = 0;
  for (int i = 0; i < rounds; ++i) {
    fingers[static_cast<std::size_t>(i % 2)].x += 1;  // one finger at a time: the middle goes half a pixel
    const detail::pair_step does = detail::pair_does(base, fingers, states);
    gone += does.place.x;
    states.own.x += std::int64_t{does.place.x} * parts;
    base = does.then;
  }
  check(gone == rounds / 2);
}

}  // namespace

// Two fingers that land on one point have no line between them: the heading begins when they part, and
// does not turn by the whole of the direction they part in.
void fingers_on_one_point_turn_nothing() {
  const std::array together{point{120, 100}, point{120, 100}};
  const std::array apart_by{point{120, 100}, point{120, 140}};  // a line that points down: 90 degrees
  const detail::pair_base base{.fingers = together, .heading = detail::tenths_of(detail::way_between(together[0], together[1]))};
  const detail::pair_states states{.turns = true, .tenths_a_number = 1, .own = {160 * parts, 120 * parts}};
  const detail::pair_step parted = detail::pair_does(base, apart_by, states);
  check(parted.turn == 0 && parted.then.heading == 900);
  const detail::pair_step again = detail::pair_does(parted.then, std::array{point{120, 100}, point{120, 100}}, states);
  check(again.turn == 0 && again.then.heading == 900);  // closing up again keeps the heading
}

// A scale keeps what a step leaves over: a pinch of a hundred steps of a pixel ends where one step of the
// whole way ends.
void small_pinches_add_up() {
  constexpr std::int32_t apart_at_first = 100;
  constexpr std::int32_t steps = 100;
  detail::pair_base base{.fingers = {point{0, 0}, point{apart_at_first, 0}}};
  std::int32_t count = same_size;
  for (std::int32_t i = 1; i <= steps; ++i) {
    const detail::pair_step step = detail::pair_does(base, {point{0, 0}, point{apart_at_first + i, 0}},
                                                     {.sizes = true, .stands = count, .scale = count, .low = 1, .high = 4096});
    count += step.scale;
    base = step.then;
  }
  check(std::abs(count - 2 * same_size) <= 1);
}

int main() {
  a_root_is_the_whole_one();
  a_direction_is_the_arc_tangent();
  small_steps_add_up();
  a_point_is_carried();
  fingers_side_by_side_only_move();
  a_drag_with_no_scale_keeps_the_size();
  half_pixels_add_up();
  fingers_on_one_point_turn_nothing();
  small_pinches_add_up();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
