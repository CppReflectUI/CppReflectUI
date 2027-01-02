// Where the board is: its satellite receiver (an LC76G, on the board's -G version only).

#pragma once

#include <chrono>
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

// A place as one number, to keep and to pass between tasks whole: latitude above, longitude below.
inline constexpr int half_bits = 32;
constexpr std::int64_t packed(place at) {
  return static_cast<std::int64_t>(at.latitude) << half_bits | static_cast<std::uint32_t>(at.longitude);
}
constexpr place unpacked(std::int64_t both) {
  return {static_cast<std::int32_t>(both >> half_bits),
          static_cast<std::int32_t>(static_cast<std::uint32_t>(both))};
}
static_assert(unpacked(packed(place{-12'345'678, -98'765'432})) == place{-12'345'678, -98'765'432});
static_assert(unpacked(packed(place{12'345'678, 98'765'432})) == place{12'345'678, 98'765'432});

// When a place is written to flash, where it survives a restart: the first one at once, after that only one
// that moved by about 50 m (450 millionths of a degree north to south), and not within 5 minutes of the
// write before, so that a walk does not wear the flash.
inline constexpr std::int32_t keeps_after_millionths = 450;
inline constexpr std::chrono::minutes keeps_no_more_often{5};
constexpr bool worth_keeping(const std::optional<place>& kept, place now, std::chrono::seconds since_written) {
  if (!kept) return true;
  const auto apart = [](std::int32_t a, std::int32_t b) { return a > b ? a - b : b - a; };
  const bool moved = apart(kept->latitude, now.latitude) >= keeps_after_millionths ||
                     apart(kept->longitude, now.longitude) >= keeps_after_millionths;
  return moved && since_written >= keeps_no_more_often;
}

// The farthest north and east that a place lies, in millionths of a degree.
inline constexpr std::int32_t most_north = 90'000'000, most_east = 180'000'000;
// The most that a sentence counts in one field: its counts have two digits.
inline constexpr int most_counted = 99;
// How many satellites one sentence that lists them names at most.
inline constexpr int satellites_a_sentence = 4;

// What one sentence that lists satellites (GSV) tells: how many the receiver expects in the sky (said by
// the first sentence of a list, else 0), how many of this sentence's have a signal, and the strongest of
// them in dB-Hz. Any other sentence gives zeros, and a field that holds no count of two digits counts as 0.
struct listed {
  int expected;
  int heard;
  int strongest;
};
listed listed_in(const char* sentence);

// Starts the receiver's task. It reads the kept place from flash first. False when no receiver answers on the bus.
bool start_place();

// The newest place the receiver gave, and nothing before its first fix or once the fix is lost.
std::optional<place> where();

// The place to show: where the receiver is now, and without a fix the last place that was kept. Nothing
// when no place was ever kept.
std::optional<place> last_place();

// Takes a place that was kept before, for `last_place`.
void restore(place kept);

// How many satellites the receiver uses.
int satellites();

// How many satellites had a signal in the receiver's last whole report, with a fix or without one.
int heard();

// One line of the receiver's text (NMEA 0183), for the task and for a check: a GGA sentence with a fix
// sets the place and the count, one without a fix takes the place away, a GSV sentence adds to the
// satellites heard until the next GGA, and any other line does nothing. A GGA sentence with a fix whose
// place is none on the earth, or no number, is such a line: the place and the count stay as they were.
void read_sentence(const char* line);

}  // namespace board
