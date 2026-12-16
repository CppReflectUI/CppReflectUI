#pragma once
// How far something that was dragged runs on after the finger leaves it.
#include "../design/design.hpp"

#include <crui/crui.hpp>
#include <crui/gesture.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>

namespace watch {

//! [carry]
// The way a state runs on when the finger left it at `speed`: the way of the token's carry time
// at that speed. It is worked out in 64 bits and kept within what an int holds, whatever the
// speed and the time are.
constexpr int carried(crui::per_second speed) {
  constexpr std::int64_t milliseconds = 1000;
  constexpr std::int64_t most         = std::numeric_limits<int>::max();
  const std::int64_t way = std::int64_t{speed.value} * tok.duration.carry->ms / milliseconds;
  return static_cast<int>(std::clamp(way, -most, most));
}
//! [carry]

}  // namespace watch
