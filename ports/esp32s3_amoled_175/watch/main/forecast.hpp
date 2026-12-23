// What Open-Meteo answers, and the address that asks it. Nothing here knows the board, so a desk checks it.

#pragma once

#include <chrono>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace forecast {

// The weather now and the day's highest and lowest, in whole degrees Celsius, with the sky as the code the
// service gives (table 4677 of the World Meteorological Organization).
struct weather {
  int sky_code;
  int now;
  int highest;
  int lowest;
  friend constexpr bool operator==(const weather&, const weather&) = default;
};

// Reads the service's answer, and nothing from an answer that lacks one of the four values.
std::optional<weather> read(std::string_view answer);

// How far the local time of the place is ahead of the universal time, which the same answer says; nothing
// from an answer that does not say it.
std::optional<std::chrono::seconds> zone(std::string_view answer);

// Writes the address that asks for the weather of a place into `into`, and says its length; nothing when it
// does not fit. The place is in millionths of a degree and is written with two decimals, so give it a place
// that is already coarse.
std::optional<std::size_t> address(int latitude, int longitude, std::span<char> into);

}  // namespace forecast
