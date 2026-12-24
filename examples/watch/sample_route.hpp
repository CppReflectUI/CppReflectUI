#pragma once

// An invented route for the checks and the scenarios, which answer where a board asks a route service.

#include "route.hpp"
#include "screens/pages.hpp"
#include "town.hpp"

#include <array>
#include <chrono>
#include <cstdint>

namespace watch {

inline constexpr ground_place shown_place{shown_latitude, shown_longitude};

// A place so many metres north and east of the shown one.
constexpr ground_place from_the_shown(int north, int east) {
  constexpr double metres_a_degree      = 111'195;
  constexpr double metres_a_degree_east = metres_a_degree * 0.6228;  // the cosine of the latitude
  constexpr double millionths           = 1'000'000;
  return {
    shown_latitude + static_cast<std::int32_t>(north * millionths / metres_a_degree),
    shown_longitude + static_cast<std::int32_t>(east * millionths / metres_a_degree_east),
  };
}

// North from the shown place, right into KING STREET, and along it to the end.
inline constexpr int to_king_street   = 340;
inline constexpr int along_the_street = 2760;
inline constexpr std::chrono::minutes sample_takes{15};
inline constexpr std::array sample_line{
  shown_place, from_the_shown(to_king_street, 0), from_the_shown(to_king_street, along_the_street)
};
inline constexpr std::array sample_turns{
  route_turn{1, turn_kind::right, "KING STREET"}, route_turn{2, turn_kind::arrive, ""}
};

inline void answer_with_the_sample() { set_the_route(sample_line, sample_turns, sample_takes); }

}  // namespace watch
