// What the power chip (AXP2101) says in its registers. Nothing here knows the board, so a desk checks it.
// The layout is the one of XPowersLib (docs/research/watch-live-data.md, "The battery").

#pragma once

#include "power.hpp"

#include <cstdint>
#include <optional>

namespace board {

inline constexpr std::uint8_t battery_is_there = 1U << 3;  // in the first status register
inline constexpr unsigned current_goes         = 5;        // the place of its three bits in the second
inline constexpr std::uint8_t into_the_cell    = 1;
inline constexpr std::uint8_t most_percent     = 100;

// The state of the battery, or nothing with no cell or while the gauge has no percentage yet.
constexpr std::optional<battery_state> battery_in(
  std::uint8_t first_status, std::uint8_t second_status, std::uint8_t percent
) {
  if ((first_status & battery_is_there) == 0 || percent > most_percent) return std::nullopt;
  return battery_state{.percent = percent, .charging = second_status >> current_goes == into_the_cell};
}

}  // namespace board
