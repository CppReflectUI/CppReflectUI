// The receiver's text: NMEA 0183, of which the GGA sentence holds the fix. Nothing here knows the board, so
// a desk checks it.

#include "place.hpp"

#include <atomic>
#include <cstdlib>
#include <cstring>

namespace board {
namespace {

// The fields of a GGA sentence, counted from the name.
constexpr int latitude_field   = 2;
constexpr int longitude_field  = 4;
constexpr int quality_field    = 6;
constexpr int satellites_field = 7;
constexpr double minutes_shift           = 100.0;
constexpr double minutes_a_degree        = 60.0;
constexpr double millionths              = 1'000'000.0;

// The place as one number, so that a reader on another task sees a whole one: latitude above, longitude below.
constexpr std::int64_t no_place = INT64_MIN;
constinit std::atomic<std::int64_t> newest{no_place};
constinit std::atomic<int> used{0};
constexpr int half_bits = 32;

// The start of field `number` of a sentence, and nothing when the sentence is shorter.
const char* field(const char* line, int number) {
  for (; number > 0 && line != nullptr; --number) {
    line = std::strchr(line, ',');
    if (line != nullptr) ++line;
  }
  return line;
}

// "ddmm.mmmm" (or "dddmm.mmmm") and the hemisphere after it, as millionths of a degree. The minutes are
// always the two digits before the point, so what stands before them is the degrees.
std::int32_t degrees(const char* text) {
  const double both    = std::strtod(text, nullptr);
  const double whole   = static_cast<int>(both / minutes_shift);
  const double minutes = both - whole * minutes_shift;
  const double value   = (whole + minutes / minutes_a_degree) * millionths;
  const char hemisphere = *field(text, 1);
  return static_cast<std::int32_t>(hemisphere == 'S' || hemisphere == 'W' ? -value : value);
}

bool is_gga(const char* line) {
  constexpr std::size_t name_at = 3;  // "$GN" or "$GP" stands before it
  return line[0] == '$' && std::strlen(line) > name_at + 2 && std::strncmp(line + name_at, "GGA", 3) == 0;
}

}  // namespace

void read_sentence(const char* line) {
  if (!is_gga(line)) return;
  const char* latitude  = field(line, latitude_field);
  const char* longitude = field(line, longitude_field);
  const char* quality   = field(line, quality_field);
  const char* count     = field(line, satellites_field);
  if (count == nullptr) return;
  used = std::atoi(count);
  if (*quality == '0' || *quality == ',') {
    newest = no_place;
    return;
  }
  const std::int64_t north = degrees(latitude);
  const std::uint32_t east = static_cast<std::uint32_t>(degrees(longitude));
  newest = north << half_bits | east;
}

std::optional<place> where() {
  const std::int64_t both = newest;
  if (both == no_place) return std::nullopt;
  return place{static_cast<std::int32_t>(both >> half_bits), static_cast<std::int32_t>(static_cast<std::uint32_t>(both))};
}

int satellites() { return used; }

}  // namespace board
