#pragma once

// How the guidance is written: a distance and its unit, when the wearer arrives, and the words for a turn
// into a way that has no name.

#include "route.hpp"

#include <chrono>
#include <span>
#include <string_view>

namespace watch {

struct distance_words {
  char number[sizeof "-2147483648.0"]{};  // what the compiler can prove; the longest is "999.0"
  const char* unit = "";
};
// To ten metres, and from a kilometre on in kilometres with one decimal.
distance_words in_words(metres far);

// "Arrive 10:24, 3.1 km", or "3.1 km to go" while `clock` ("10:09") says no time.
void write_the_rest(
  std::string_view clock, std::chrono::seconds time_left, metres left, std::span<char> into
);

const char* words_of(turn_kind kind);

}  // namespace watch
