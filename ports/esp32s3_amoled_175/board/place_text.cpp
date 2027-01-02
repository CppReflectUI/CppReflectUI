// The receiver's text: NMEA 0183, of which the GGA sentence holds the fix. Nothing here knows the board, so
// a desk checks it.

#include "place.hpp"

#include <atomic>
#include <cmath>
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

// "ddmm.mmmm" (or "dddmm.mmmm") as millionths of a degree. The minutes are always the two digits before
// the point, so what stands before them is the degrees. Nothing for a number below zero, for minutes of 60
// or more, and for what is no number.
std::optional<double> millionths_of(double both) {
  if (!(both >= 0)) return std::nullopt;
  const double whole   = std::floor(both / minutes_shift);
  const double minutes = both - whole * minutes_shift;
  if (!(minutes < minutes_a_degree)) return std::nullopt;
  return (whole + minutes / minutes_a_degree) * millionths;
}

// The number of a field in that form and the hemisphere after it, as millionths of a degree: south and west
// are below zero. Nothing for a field that holds no such number, or one beyond `most`.
std::optional<std::int32_t> degrees(const char* text, std::int32_t most) {
  char* end         = nullptr;
  const double both = std::strtod(text, &end);
  const auto value  = end == text ? std::nullopt : millionths_of(both);
  if (!value || *value > most) return std::nullopt;
  const char hemisphere = *field(text, 1);
  return static_cast<std::int32_t>(hemisphere == 'S' || hemisphere == 'W' ? -*value : *value);
}

bool is_kind(const char* line, const char* kind) {
  constexpr std::size_t name_at = 3;  // "$GN" or "$GP" stands before it
  return line[0] == '$' && std::strlen(line) > name_at + 2 && std::strncmp(line + name_at, kind, 3) == 0;
}

constexpr int decimal = 10;  // the base a sentence writes its counts in

// The count in a field, and 0 for a field that is empty or missing, or holds no count of two digits.
int number_at(const char* line, int number) {
  const char* text = field(line, number);
  if (text == nullptr) return 0;
  const long read = std::strtol(text, nullptr, decimal);
  return read >= 0 && read <= most_counted ? static_cast<int>(read) : 0;
}

// A GSV sentence names its satellites with four fields each, from field 4 on; the fourth is the signal.
constexpr int sentence_number_field = 2, expected_field = 3, first_satellite = 4, fields_a_satellite = 4,
              signal_field = 3;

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
  if (field(line, satellites_field) == nullptr) return;
  const char* quality = field(line, quality_field);
  if (*quality == '0' || *quality == ',') {
    used   = number_at(line, satellites_field);
    newest = no_place;
    return;
  }
  const auto north = degrees(field(line, latitude_field), most_north);
  const auto east  = degrees(field(line, longitude_field), most_east);
  if (!north || !east) return;
  used   = number_at(line, satellites_field);
  newest = packed({*north, *east});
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
