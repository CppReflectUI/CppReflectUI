// Where the board is: its satellite receiver (an LC76G, on the board's -G version only).

#pragma once

#include <cstdint>
#include <optional>

namespace board {

// A place on the earth, in millionths of a degree: north and east are positive.
struct place {
  std::int32_t latitude;
  std::int32_t longitude;
  friend constexpr bool operator==(place, place) = default;
};

// The place to tell an outside service: on a grid of a hundredth of a degree, which is 1.1 km from north
// to south, so that the service learns the neighbourhood and not the house.
inline constexpr std::int32_t coarse_step = 10'000;
constexpr std::int32_t coarse(std::int32_t exact) {
  const std::int32_t half = exact < 0 ? -coarse_step / 2 : coarse_step / 2;
  return (exact + half) / coarse_step * coarse_step;
}
constexpr place coarse(place exact) { return {coarse(exact.latitude), coarse(exact.longitude)}; }

static_assert(coarse(place{12'345'678, -98'765'432}) == place{12'350'000, -98'770'000});
static_assert(coarse(place{12'344'999, -98'764'999}) == place{12'340'000, -98'760'000});
static_assert(coarse(place{4'999, -4'999}) == place{0, 0});

// Starts the receiver's task. False when no receiver answers on the bus.
bool start_place();

// The newest place the receiver gave, and nothing before its first fix or once the fix is lost.
std::optional<place> where();

// How many satellites the receiver uses.
int satellites();

// One line of the receiver's text (NMEA 0183), for the task and for a check: a GGA sentence with a fix
// sets the place and the count, one without a fix takes the place away, and any other line does nothing.
void read_sentence(const char* line);

}  // namespace board
