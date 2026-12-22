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
constinit std::atomic<std::int64_t> remembered{no_place};
constinit std::atomic<int> used{0};
constinit std::atomic<int> signals{0};  // of the last whole report
constinit int tally = 0;                // of the report that is being read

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

bool is_kind(const char* line, const char* kind) {
  constexpr std::size_t name_at = 3;  // "$GN" or "$GP" stands before it
  return line[0] == '$' && std::strlen(line) > name_at + 2 && std::strncmp(line + name_at, kind, 3) == 0;
}

// The number in a field, and 0 for one that is empty or missing.
int number_at(const char* line, int number) {
  const char* text = field(line, number);
  return text == nullptr ? 0 : std::atoi(text);
}

// A GSV sentence names up to four satellites, four fields each, from field 4 on; the fourth is the signal.
constexpr int sentence_number_field = 2, expected_field = 3, first_satellite = 4, fields_a_satellite = 4,
              satellites_a_sentence = 4, signal_field = 3;

}  // namespace

listed listed_in(const char* line) {
  listed told{};
  if (!is_kind(line, "GSV")) return told;
  if (number_at(line, sentence_number_field) == 1) told.expected = number_at(line, expected_field);
  for (int i = 0; i < satellites_a_sentence; ++i) {
    const int signal = number_at(line, first_satellite + i * fields_a_satellite + signal_field);
    told.heard      += signal > 0;
    told.strongest   = signal > told.strongest ? signal : told.strongest;
  }
  return told;
}

void read_sentence(const char* line) {
  tally += listed_in(line).heard;
  if (!is_kind(line, "GGA")) return;
  signals = tally;  // a report begins with its GGA: what was listed since the one before is that report's
  tally   = 0;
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
  newest = packed({degrees(latitude), degrees(longitude)});
}

std::optional<place> where() {
  const std::int64_t both = newest;
  if (both == no_place) return std::nullopt;
  return unpacked(both);
}

std::optional<place> last_place() {
  if (const auto live = where()) return live;
  const std::int64_t both = remembered;
  if (both == no_place) return std::nullopt;
  return unpacked(both);
}

void restore(place kept) { remembered = packed(kept); }

int satellites() { return used; }

int heard() { return signals; }

}  // namespace board
