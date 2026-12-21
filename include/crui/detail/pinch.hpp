#pragma once

// What two fingers do to a thing under them, in whole numbers: how far apart they went is its size, how the
// line between them turned is its heading, and a point of the thing goes where it has to, so that what was
// under each finger stays under it.
//
// A step leaves a part smaller than one of a state's numbers. The part is kept and goes into the next step,
// so many small steps give what one large step gives.

#include <crui/detail/fingers.hpp>
#include <crui/display.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace crui::detail {

// The largest count of a scale: a count times what a step keeps of it times how far apart two fingers are
// stays within 64 bits.
inline constexpr std::int32_t most_scale_count = 1 << 20;

// What a step keeps of a pixel and of a tenth of a degree.
inline constexpr std::int32_t step_parts = 256;

// Turns in tenths of a degree.
inline constexpr std::int32_t full_turn = 3600;
inline constexpr std::int32_t half_turn = full_turn / 2;
inline constexpr std::int32_t quarter_turn = full_turn / 4;
inline constexpr std::int32_t eighth_turn = full_turn / 8;

// The whole number of `unit`s nearest to `of`.
constexpr std::int64_t nearest(std::int64_t of, std::int64_t unit) noexcept {
  constexpr std::int64_t halves = 2;
  return (of >= 0 ? of + unit / halves : of - unit / halves) / unit;
}

// How large a number is, whichever way it points. (std::abs of a 64-bit number is no constant in libstdc++ 16.)
constexpr std::int64_t size_of(std::int64_t v) noexcept {
  return v < 0 ? -v : v;
}

// The whole root of a number: the largest whole number whose square is no more.
constexpr std::uint32_t whole_root(std::uint64_t of) noexcept {
  constexpr int bits_a_round = 2;                                // two bits of the number give one bit of the root
  constexpr std::uint64_t first_bit = std::uint64_t{1} << 62;    // the highest even bit of 64
  std::uint64_t root = 0;
  for (std::uint64_t bit = first_bit; bit != 0; bit >>= bits_a_round) {
    const std::uint64_t trial = root + bit;
    root >>= 1;
    if (of < trial) continue;
    of -= trial;
    root += bit;
  }
  return static_cast<std::uint32_t>(root);
}

// A way from one point to another.
struct way {
  std::int64_t x = 0;
  std::int64_t y = 0;
};

constexpr way way_between(point from, point to) noexcept {
  return {std::int64_t{to.x} - from.x, std::int64_t{to.y} - from.y};
}

// How long a way is, in parts of a pixel.
constexpr std::int64_t long_in_parts(way w) noexcept {
  return whole_root(static_cast<std::uint64_t>(w.x * w.x + w.y * w.y) * step_parts * step_parts);
}

// A slope of one, as tenths_of_slope takes it.
inline constexpr std::int64_t steepest = 32768;

// The angle whose tangent is `slope`, for a slope from 0 to `steepest`, in parts of a tenth of a degree: 0
// to 45 degrees. It is the line through both ends, bent: in radians
// (pi / 4) z + z (1 - z) (0.2447 + 0.0663 z), which is within 0.0015 of the angle.
constexpr std::int64_t tenths_of_slope(std::int64_t slope) noexcept {
  constexpr std::int64_t bend = 35892;       // 0.2447 rad is 140.203 tenths of a degree, in parts
  constexpr std::int64_t bend_more = 9725;   // 0.0663 rad is 37.987 tenths of a degree, in parts
  const std::int64_t line = slope * eighth_turn * step_parts / steepest;
  const std::int64_t bent = slope * (steepest - slope) / steepest * (bend + bend_more * slope / steepest) / steepest;
  return line + bent;
}

// The angle of a way that points right and down, or along an axis, in tenths of a degree: 0 to 900.
constexpr std::int32_t tenths_in_a_quarter(std::int64_t right, std::int64_t down) noexcept {
  const bool steep = down > right;
  const std::int64_t slope = (steep ? right : down) * steepest / (steep ? down : right);
  const auto tenths = static_cast<std::int32_t>(nearest(tenths_of_slope(slope), step_parts));
  return steep ? quarter_turn - tenths : tenths;
}

// The direction of a way in tenths of a degree, from 0 up to a full turn: 0 along x, and more as the way
// turns towards y. On a screen y points down, so it grows clockwise, as LVGL's angles do. A way of no
// length has the direction 0.
constexpr std::int32_t tenths_of(way w) noexcept {
  if (w.x == 0 && w.y == 0) return 0;
  std::int32_t tenths = tenths_in_a_quarter(size_of(w.x), size_of(w.y));
  if (w.x < 0) tenths = half_turn - tenths;
  if (w.y < 0) tenths = full_turn - tenths;
  return tenths % full_turn;
}

// How far a direction turned, the short way round: from above minus a half turn up to a half turn.
constexpr std::int32_t turn_between(std::int32_t before, std::int32_t now) noexcept {
  const std::int32_t by = now - before;
  if (by > half_turn) return by - full_turn;
  if (by <= -half_turn) return by + full_turn;
  return by;
}

// What a step gives a state: its number, and the part of one that the next step gets.
struct stepped {
  std::int32_t number = 0;
  std::int32_t part = 0;
};

// What a step keeps of one count of a scale. A scale is multiplied, so what a step loses is a share of the
// scale and not of a count: a pinch of a thousand small steps ends within a count of one large step.
inline constexpr std::int32_t scale_parts = 65536;

// A scale's count after the fingers went from `before` apart to `now` apart, kept between two limits. A
// limit keeps no part.
constexpr stepped sized(stepped scale, std::int64_t now, std::int64_t before, std::int32_t low, std::int32_t high) noexcept {
  if (before == 0) return scale;
  const std::int64_t exact = nearest((std::int64_t{scale.number} * scale_parts + scale.part) * now, before);
  const std::int64_t count = nearest(exact, scale_parts);
  if (count < low) return {low, 0};
  if (count > high) return {high, 0};
  return {static_cast<std::int32_t>(count), static_cast<std::int32_t>(exact - count * scale_parts)};
}

// The numbers a heading goes by for `tenths` tenths of a degree, when one number is `unit` of them.
constexpr stepped turned_by(std::int32_t tenths, std::int32_t unit) noexcept {
  return {tenths / unit, tenths % unit};
}

// A turn, as the way it takes the x axis to, of any length: turning a way by it is two products and a division.
struct spin {
  std::int64_t along = 1;
  std::int64_t across = 0;
  std::int64_t length = 1;
};

// The turn that takes the direction of `before` to the direction of `now`.
constexpr spin spin_between(way before, way now) noexcept {
  const std::int64_t along = before.x * now.x + before.y * now.y;
  const std::int64_t across = before.x * now.y - before.y * now.x;
  const std::int64_t length = whole_root(static_cast<std::uint64_t>(along * along + across * across));
  return length == 0 ? spin{} : spin{along, across, length};
}

// A place in parts of a pixel.
struct exact_place {
  std::int64_t x = 0;
  std::int64_t y = 0;
};

// The middle of the fingers.
constexpr exact_place middle_of(const std::array<point, touch_fingers>& at) noexcept {
  static_assert(touch_fingers == 2, "the middle of two points");
  constexpr std::int64_t each = step_parts / static_cast<std::int32_t>(touch_fingers);
  return {(std::int64_t{at[0].x} + at[1].x) * each, (std::int64_t{at[0].y} + at[1].y) * each};
}

// Where a point of the thing lies after the fingers moved: it turns about their middle, its way from the
// middle grows by `larger` over `smaller`, and it goes with the middle.
constexpr exact_place carried(exact_place at, exact_place middle_before, exact_place middle_now, spin turn,
                              std::int64_t larger, std::int64_t smaller) noexcept {
  const way from_middle{at.x - middle_before.x, at.y - middle_before.y};
  const way turned_way{nearest(turn.along * from_middle.x - turn.across * from_middle.y, turn.length),
                       nearest(turn.across * from_middle.x + turn.along * from_middle.y, turn.length)};
  return {middle_now.x + nearest(turned_way.x * larger, smaller), middle_now.y + nearest(turned_way.y * larger, smaller)};
}

// The two fingers at the read the states last followed, and what the steps to there kept.
struct pair_base {
  std::array<point, touch_fingers> fingers{};
  std::int32_t heading = 0;    // of the line between them, in tenths of a degree
  std::int32_t part_of_scale = 0;
  std::int32_t part_of_turn = 0;
  point part_of_place{};
};

// Where the states of a drag stand when two fingers move them.
struct pair_states {
  bool sizes = false;                // a scale follows the fingers
  std::int32_t stands = 1;           // its count as the state holds it; 1 when none follows
  std::int32_t scale = 1;            // the count a step starts from: the state's, kept between the limits
  std::int32_t low = 1;              // and its limits
  std::int32_t high = 1;
  bool turns = false;                // a heading follows them
  std::int32_t tenths_a_number = 1;  // tenths of a degree in one of its numbers
  exact_place own{};                 // the point the thing is sized and turned about, on the screen
};

// What two fingers do to the states in one step.
struct pair_step {
  std::int32_t scale = 0;  // the numbers the scale and the heading go by,
  std::int32_t turn = 0;
  point place{};           // and the pixels the thing's own point goes by
  pair_base then{};        // the base of the next step
};

constexpr pair_step pair_does(const pair_base& base, const std::array<point, touch_fingers>& now, const pair_states& states) noexcept {
  const way line_before = way_between(base.fingers[0], base.fingers[1]);
  const way line_now = way_between(now[0], now[1]);
  const stepped scale = states.sizes ? sized({states.scale, base.part_of_scale}, long_in_parts(line_now),
                                             long_in_parts(line_before), states.low, states.high)
                                     : stepped{states.scale, 0};
  // A line of no length has no direction: the heading stays where it was, and a turn starts when there is one.
  const bool had_a_line = long_in_parts(line_before) > 0;
  const std::int32_t heading = long_in_parts(line_now) > 0 ? tenths_of(line_now) : base.heading;
  const stepped turn = states.turns ? turned_by(base.part_of_turn + (had_a_line ? turn_between(base.heading, heading) : 0),
                                                states.tenths_a_number)
                                    : stepped{};
  const spin about = states.turns ? spin_between(line_before, line_now) : spin{};
  const exact_place at{states.own.x + base.part_of_place.x, states.own.y + base.part_of_place.y};
  const exact_place to = carried(at, middle_of(base.fingers), middle_of(now), about, scale.number, states.scale);
  const way gone{to.x - states.own.x, to.y - states.own.y};
  const point by{static_cast<std::int32_t>(nearest(gone.x, step_parts)), static_cast<std::int32_t>(nearest(gone.y, step_parts))};
  return {.scale = scale.number - states.stands,
          .turn = turn.number,
          .place = by,
          .then = {.fingers = now,
                   .heading = heading,
                   .part_of_scale = scale.part,
                   .part_of_turn = turn.part,
                   .part_of_place = {static_cast<std::int32_t>(gone.x - std::int64_t{by.x} * step_parts),
                                     static_cast<std::int32_t>(gone.y - std::int64_t{by.y} * step_parts)}}};
}

// How far the finger that went farthest has gone, along x or y.
constexpr std::int32_t farthest(const std::array<point, touch_fingers>& from, const std::array<point, touch_fingers>& to) noexcept {
  std::int32_t most = 0;
  for (std::size_t i = 0; i < touch_fingers; ++i)
    most = std::max({most, static_cast<std::int32_t>(size_of(to[i].x - from[i].x)), static_cast<std::int32_t>(size_of(to[i].y - from[i].y))});
  return most;
}

}  // namespace crui::detail
