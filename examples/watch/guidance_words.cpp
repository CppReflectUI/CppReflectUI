#include "guidance_words.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <iterator>
#include <optional>
#include <utility>

namespace watch {
namespace {

constexpr int a_kilometre = 1000;
constexpr int a_tenth     = a_kilometre / 10;
constexpr int farthest    = 999 * a_kilometre;  // what a number has room for
constexpr int steps_of    = 10;

// The number that stands in `text` at `at`, in two digits; nothing for another text.
std::optional<int> two_digits(std::string_view text, std::size_t at) {
  const std::string_view part = text.substr(std::min(at, text.size()), 2);
  int read                    = 0;
  const char* const end       = part.data() + part.size();
  const auto parsed           = std::from_chars(part.data(), end, read);
  if (part.size() != 2 || parsed.ec != std::errc{} || parsed.ptr != end || read < 0)
    return std::nullopt;
  return read;
}

// "10:09" in minutes after midnight.
std::optional<std::chrono::minutes> read_clock(std::string_view text) {
  const auto hours = two_digits(text, 0), minutes = two_digits(text, 3);
  if (!hours || !minutes || text.size() != 5 || text[2] != ':') return std::nullopt;
  return std::chrono::hours{*hours} + std::chrono::minutes{*minutes};
}

int tenths_of_a_kilometre(metres far) {
  return (std::min(far.value, farthest) + a_tenth / 2) / a_tenth;
}

// In the order of `turn_kind`.
constexpr const char* turn_words[]{
  "Straight on",
  "Roundabout",
  "Keep left",
  "Turn left",
  "Sharp left",
  "Keep right",
  "Turn right",
  "Sharp right",
  "Turn round",
  "Your destination"
};
static_assert(std::size(turn_words) == std::to_underlying(turn_kind::arrive) + 1);

}  // namespace

distance_words in_words(metres far) {
  distance_words words;
  const int rounded = (std::max(far.value, 0) + steps_of / 2) / steps_of * steps_of;
  if (rounded < a_kilometre) {
    std::snprintf(words.number, sizeof words.number, "%d", rounded);
    words.unit = "M";
    return words;
  }
  const int tenths = tenths_of_a_kilometre(far);
  std::snprintf(words.number, sizeof words.number, "%d.%d", tenths / 10, tenths % 10);
  words.unit = "KM";
  return words;
}

void write_the_rest(
  std::string_view clock, std::chrono::seconds time_left, metres left, std::span<char> into
) {
  const distance_words far = in_words(left);
  const char* const unit   = *far.unit == 'K' ? "km" : "m";
  const auto now           = read_clock(clock);
  if (!now) {
    std::snprintf(into.data(), into.size(), "%s %s to go", far.number, unit);
    return;
  }
  const auto then =
    (*now + std::chrono::ceil<std::chrono::minutes>(time_left)) % std::chrono::days{1};
  const auto hour = std::chrono::floor<std::chrono::hours>(then);
  std::snprintf(
    into.data(),
    into.size(),
    "Arrive %02d:%02d, %s %s",
    static_cast<int>(hour.count()),
    static_cast<int>((then - hour).count()),
    far.number,
    unit
  );
}

const char* words_of(turn_kind kind) { return turn_words[std::to_underlying(kind)]; }

}  // namespace watch
