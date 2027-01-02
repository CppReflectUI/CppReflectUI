#include "forecast.hpp"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <system_error>

namespace forecast {
namespace {

using namespace std::string_view_literals;

// The number after `key` in `text`, which stands in `part` (the object's name with its opening brace).
std::optional<double> number(std::string_view text, std::string_view part, std::string_view key) {
  const std::size_t within = text.find(part);
  if (within == text.npos) return std::nullopt;
  const std::size_t at = text.find(key, within);
  if (at == text.npos) return std::nullopt;
  double read       = 0;
  const char* first = text.data() + at + key.size();
  if (std::from_chars(first, text.data() + text.size(), read).ec != std::errc{}) return std::nullopt;
  return read;
}

// The whole number nearest to what was read, and nothing for a number below `least` or above `most`, or
// for what is no number.
std::optional<int> whole(std::optional<double> read, int least, int most) {
  if (!read || !(*read >= least && *read <= most)) return std::nullopt;
  return static_cast<int>(std::lround(*read));
}

constexpr int millionths_a_hundredth = 10'000;
constexpr int hundredths             = 100;

// "-0.25" from -250000: the sign is written apart, because the whole part of it is no negative number.
int write(int millionths, char* into, std::size_t room) {
  const int all = std::abs(millionths) / millionths_a_hundredth;
  return std::snprintf(into, room, "%s%d.%02d", millionths < 0 ? "-" : "", all / hundredths, all % hundredths);
}

}  // namespace

std::optional<weather> read(std::string_view answer) {
  const auto now  = whole(number(answer, R"("current":{)"sv, R"("temperature_2m":)"sv), coldest, hottest);
  const auto sky  = whole(number(answer, R"("current":{)"sv, R"("weather_code":)"sv), 0, last_sky_code);
  const auto high = whole(number(answer, R"("daily":{)"sv, R"("temperature_2m_max":[)"sv), coldest, hottest);
  const auto low  = whole(number(answer, R"("daily":{)"sv, R"("temperature_2m_min":[)"sv), coldest, hottest);
  if (!now || !sky || !high || !low) return std::nullopt;
  return weather{.sky_code = *sky, .now = *now, .highest = *high, .lowest = *low};
}

std::optional<std::chrono::seconds> zone(std::string_view answer) {
  const auto ahead = number(answer, "{"sv, R"("utc_offset_seconds":)"sv);
  constexpr double seconds_a_day = 24 * 60 * 60;
  constexpr double rounds_to_a_day = seconds_a_day - 0.5;  // from here std::lround gives a whole day
  if (!ahead || !(std::abs(*ahead) < rounds_to_a_day)) return std::nullopt;
  return std::chrono::seconds{std::lround(*ahead)};
}

std::optional<std::size_t> address(int latitude, int longitude, std::span<char> into) {
  constexpr std::size_t longest_number = 12;
  char north[longest_number], east[longest_number];
  write(latitude, north, sizeof north);
  write(longitude, east, sizeof east);
  const int length = std::snprintf(
    into.data(), into.size(),
    "https://api.open-meteo.com/v1/forecast?latitude=%s&longitude=%s"
    "&current=temperature_2m,weather_code&daily=temperature_2m_max,temperature_2m_min"
    "&forecast_days=1&timezone=auto",
    north, east
  );
  if (length < 0 || static_cast<std::size_t>(length) >= into.size()) return std::nullopt;
  return static_cast<std::size_t>(length);
}

}  // namespace forecast
