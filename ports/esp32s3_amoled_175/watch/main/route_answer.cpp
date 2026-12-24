#include "route_answer.hpp"

#include <crui/json.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace route_answer {
namespace {

using namespace std::string_view_literals;
using crui::json::kind;
using crui::json::value;
using watch::ground_place;
using watch::route_turn;
using watch::turn_kind;

// A character of a JSON string as it is meant: in UTF-8, or one byte of a character that is written as it is.
struct meant {
  char bytes[3]{};
  std::size_t size = 0;
};

meant in_utf8(unsigned code) {
  const auto low = [](unsigned bits) { return static_cast<char>(0x80U | (bits & 0x3FU)); };
  // Half of a pair, which no street needs, and a zero, which would end the text.
  if (code == 0 || (code >= 0xD800U && code < 0xE000U)) return {};
  if (code < 0x80U) return {{static_cast<char>(code)}, 1};
  if (code < 0x800U) return {{static_cast<char>(0xC0U | (code >> 6U)), low(code)}, 2};
  return {{static_cast<char>(0xE0U | (code >> 12U)), low(code >> 6U), low(code)}, 3};
}

char taken(std::string_view& from) {
  const char c = from.front();
  from.remove_prefix(1);
  return c;
}

meant next_character(std::string_view& from) {
  const char c = taken(from);
  if (c != '\\' || from.empty()) return {{c}, 1};
  const char escaped = taken(from);
  if (escaped != 'u') return {{"bfnrt"sv.contains(escaped) ? ' ' : escaped}, 1};
  constexpr std::size_t digits = 4;
  const auto text              = from.substr(0, digits);
  unsigned code                = 0;
  std::from_chars(text.data(), text.data() + text.size(), code, 16);
  from.remove_prefix(text.size());
  return in_utf8(code);
}

// Takes the last character off when only its first bytes are there.
std::size_t whole_characters(std::string_view text) {
  const auto continues = [](char byte) { return (static_cast<unsigned char>(byte) & 0xC0U) == 0x80U; };
  std::size_t start    = text.size();
  while (start > 0 && continues(text[start - 1])) --start;
  if (start == 0) return text.size();
  const auto lead          = static_cast<unsigned char>(text[start - 1]);
  const std::size_t follow = lead >= 0xF0U ? 3 : lead >= 0xE0U ? 2 : lead >= 0xC0U ? 1 : 0;
  return text.size() - start < follow ? start - 1 : text.size();
}

void write_street(std::string_view written, char (&into)[watch::street_bytes]) {
  std::size_t size = 0;
  while (!written.empty()) {
    const meant c = next_character(written);
    if (size + c.size >= sizeof into) break;
    std::memcpy(into + size, c.bytes, c.size);
    size += c.size;
  }
  into[whole_characters({into, size})] = 0;
}

// The line comes as differences of latitude and longitude in millionths, five bits a letter ("encoded
// polyline"). Each function takes its part off the front.
constexpr int bits_a_letter       = 5;
constexpr unsigned first_letter   = 63;
constexpr unsigned more_follows   = 0x20;
constexpr int most_bits           = 30;  // of a difference: a whole turn of the world needs 30
constexpr std::int64_t north_pole = 90'000'000;
constexpr std::int64_t date_line  = 180'000'000;

std::optional<std::int64_t> difference(std::string_view& shape) {
  std::uint64_t bits = 0;
  for (int shift = 0; shift <= most_bits && !shape.empty(); shift += bits_a_letter) {
    const meant letter  = next_character(shape);
    const unsigned part = static_cast<unsigned char>(letter.bytes[0]) - first_letter;
    if (part >= 2 * more_follows) return std::nullopt;
    bits |= std::uint64_t{part % more_follows} << shift;
    if (part < more_follows) {
      const auto half = static_cast<std::int64_t>(bits >> 1U);
      return (bits & 1U) != 0 ? -half - 1 : half;
    }
  }
  return std::nullopt;
}

struct running {
  std::int64_t latitude  = 0;
  std::int64_t longitude = 0;

  bool move(std::string_view& shape) {
    const auto north = difference(shape);
    const auto east  = north ? difference(shape) : std::nullopt;
    if (!east) return false;
    latitude += *north;
    longitude += *east;
    return std::abs(latitude) <= north_pole && std::abs(longitude) <= date_line;
  }
};

std::optional<std::size_t> read_line(std::string_view shape, std::span<ground_place> into) {
  running at;
  std::size_t count = 0;
  for (; !shape.empty(); ++count) {
    if (count == into.size() || !at.move(shape)) return std::nullopt;
    into[count] = {static_cast<std::int32_t>(at.latitude), static_cast<std::int32_t>(at.longitude)};
  }
  return count;
}

// Valhalla's numbers for its maneuvers, by their place in this table. A start, a street that changes its name, one
// that goes on, a stair or a door asks for no turn.
constexpr std::optional<turn_kind> no_turn = std::nullopt;
constexpr std::optional<turn_kind> kinds[] = {
  no_turn,                 // none
  no_turn,                 // start
  no_turn,                 // start, right
  no_turn,                 // start, left
  turn_kind::arrive,       // destination
  turn_kind::arrive,       // destination, right
  turn_kind::arrive,       // destination, left
  no_turn,                 // becomes
  no_turn,                 // continue
  turn_kind::slight_right, // slight right
  turn_kind::right,        // right
  turn_kind::sharp_right,  // sharp right
  turn_kind::back,         // U-turn, right
  turn_kind::back,         // U-turn, left
  turn_kind::sharp_left,   // sharp left
  turn_kind::left,         // left
  turn_kind::slight_left,  // slight left
  turn_kind::ahead,        // ramp, straight
  turn_kind::slight_right, // ramp, right
  turn_kind::slight_left,  // ramp, left
  turn_kind::slight_right, // exit, right
  turn_kind::slight_left,  // exit, left
  turn_kind::ahead,        // stay straight
  turn_kind::slight_right, // stay right
  turn_kind::slight_left,  // stay left
  no_turn,                 // merge
  turn_kind::roundabout,   // roundabout, in
};

// A whole number of the answer from 0 to `most`; nothing for anything else.
std::optional<std::size_t> count_of(value v, std::size_t most) {
  if (!v.is(kind::number)) return std::nullopt;
  const double read = v.number();
  if (!(read >= 0 && read <= static_cast<double>(most))) return std::nullopt;
  return static_cast<std::size_t>(read);
}

std::string_view street_of(value maneuver) {
  const value begins = maneuver["begin_street_names"].at(0);
  return (begins ? begins : maneuver["street_names"].at(0)).string();
}

std::optional<turn_kind> kind_of(value maneuver) {
  const auto number = count_of(maneuver["type"], std::size(kinds) - 1);
  return number ? kinds[*number] : no_turn;
}

std::optional<std::size_t> read_turns(value maneuvers, std::span<route_turn> into) {
  std::size_t count = 0;
  for (const value maneuver : maneuvers.elements()) {
    const auto kind = kind_of(maneuver);
    if (!kind) continue;
    const auto at = count_of(maneuver["begin_shape_index"], watch::most_route_points);
    if (!at || count == into.size()) return std::nullopt;
    into[count] = {.at = *at, .kind = *kind};
    write_street(street_of(maneuver), into[count++].street);
  }
  return count;
}

}  // namespace

bool read(std::string_view answer, workspace& work, watch::route& into) {
  into.drop();
  constexpr std::size_t longest_time = 1'000'000;  // seconds, which is eleven days
  const auto document                = value::parse(answer);
  if (!document) return false;
  const value trip  = (*document)["trip"];
  const value leg   = trip["legs"].at(0);
  const auto takes  = count_of(trip["summary"]["time"], longest_time);
  const auto points = read_line(leg["shape"].string(), work.line);
  if (!takes || !points || *points == 0) return false;
  const auto turns = read_turns(leg["maneuvers"], work.turns);
  if (!turns) return false;
  return into.take(
    std::span{work.line}.first(*points), std::span{work.turns}.first(*turns), std::chrono::seconds{*takes}
  );
}

namespace {

// "-0.250000" from -250000: the sign is written apart, because the whole part of it is no negative number.
constexpr std::size_t longest_number = 16;
void write(std::int32_t millionths, char (&into)[longest_number]) {
  constexpr int a_degree = 1'000'000;
  const int all          = std::abs(static_cast<int>(millionths));
  std::snprintf(into, sizeof into, "%s%d.%06d", millionths < 0 ? "-" : "", all / a_degree, all % a_degree);
}

}  // namespace

std::optional<std::size_t> question(ground_place from, ground_place to, watch::travel how, std::span<char> into) {
  char numbers[4][longest_number];
  write(from.latitude, numbers[0]);
  write(from.longitude, numbers[1]);
  write(to.latitude, numbers[2]);
  write(to.longitude, numbers[3]);
  const int length = std::snprintf(
    into.data(), into.size(),
    R"({"locations":[{"lat":%s,"lon":%s},{"lat":%s,"lon":%s}],"costing":"%s","directions_type":"maneuvers"})",
    numbers[0], numbers[1], numbers[2], numbers[3], how == watch::travel::on_foot ? "pedestrian" : "bicycle"
  );
  if (length < 0 || static_cast<std::size_t>(length) >= into.size()) return std::nullopt;
  return static_cast<std::size_t>(length);
}

}  // namespace route_answer
