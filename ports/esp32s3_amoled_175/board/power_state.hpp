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

// The limits of the charge (AXP2101 datasheet V1.0, registers 0x62 and 0x64): the low bits of each register are a
// step of its table, and the others are not ours.
inline constexpr std::uint8_t charge_current_bits = 0b1'1111;
inline constexpr std::uint8_t charge_at_300_ma    = 9;
inline constexpr std::uint8_t charge_voltage_bits = 0b111;
inline constexpr std::uint8_t charge_to_4_2_v     = 3;

// The chip's own switches (datasheet V1.0, 6.13.2.7, register 0x10): bit 1 takes every output off and on again and
// puts the registers back as at a start; the chip clears the bit itself.
inline constexpr std::uint8_t restarts_the_power = 1U << 1;

constexpr std::uint8_t with_bits(std::uint8_t before, std::uint8_t mask, std::uint8_t value) {
  return static_cast<std::uint8_t>((before & ~mask) | (value & mask));
}

}  // namespace board
