// A desk check of the forecast's reader and its address, with invented places and an invented answer.
#include "forecast.hpp"

#include <cstdio>
#include <format>
#include <optional>
#include <string_view>

namespace {

// What the reader makes of an answer with these four values, each written as it would stand in the answer.
std::optional<forecast::weather> read_with(std::string_view now, std::string_view sky, std::string_view highest,
                                           std::string_view lowest) {
  return forecast::read(std::format(R"({{"current":{{"temperature_2m":{},"weather_code":{}}},)"
                                    R"("daily":{{"temperature_2m_max":[{}],"temperature_2m_min":[{}]}}}})",
                                    now, sky, highest, lowest));
}

// Each check below gives 0, or the number that this program ends with when the check fails.

int the_ends_are_weather() {
  if (read_with("99", "0", "-99", "-99") != forecast::weather{.sky_code = 0, .now = 99, .highest = -99, .lowest = -99})
    return 11;
  if (!read_with("3", "99", "4", "-2")) return 12;
  return 0;
}

// A value that is no number makes the whole answer none.
int no_number_is_weather() {
  if (read_with("1e30", "3", "4.1", "-2.6") || read_with("nan", "3", "4", "-2") || read_with("inf", "3", "4", "-2"))
    return 13;
  return 0;
}

// So does a value beyond the coldest, the hottest or the table.
int nothing_beyond_the_ends_is_weather() {
  if (read_with("100", "3", "4", "-2") || read_with("3", "3", "900", "-2") || read_with("3", "3", "4", "-900"))
    return 14;
  if (read_with("3", "-7", "4", "-2") || read_with("3", "100", "4", "-2") || read_with("3", "nan", "4", "-2"))
    return 15;
  return 0;
}

}  // namespace

int main() {
  using namespace std::string_view_literals;
  // The units come first in a real answer and name the same keys: the reader must pass them.
  constexpr auto answer =
    R"({"latitude":12.5,"utc_offset_seconds":-12600,"timezone":"Invented/Place","current_units":{"temperature_2m":"°C","weather_code":"wmo code"},)"
    R"("current":{"time":"2030-01-01T12:00","interval":900,"temperature_2m":-3.6,"weather_code":61},)"
    R"("daily_units":{"temperature_2m_max":"°C"},)"
    R"("daily":{"time":["2030-01-01"],"temperature_2m_max":[2.4],"temperature_2m_min":[-7.5]}})"sv;
  const auto read = forecast::read(answer);
  if (read != forecast::weather{.sky_code = 61, .now = -4, .highest = 2, .lowest = -8}) return 1;
  if (forecast::read(R"({"current":{"temperature_2m":1.0}})"sv)) return 2;
  if (forecast::read("not an answer"sv)) return 3;
  // An answer cut off inside a number, or right after a key, is read to its end and no further.
  if (forecast::read(answer.substr(0, answer.find("[-7.5]"sv) + 1))) return 7;
  if (forecast::zone(answer) != std::chrono::seconds{-12600}) return 8;
  if (forecast::zone("{}"sv) || forecast::zone(R"({"utc_offset_seconds":)"sv)) return 9;
  if (forecast::zone(R"({"utc_offset_seconds":1e300})"sv) || forecast::zone(R"({"utc_offset_seconds":nan})"sv)) return 10;
  // An offset that rounds to a whole day is none, on either side of zero; one that rounds below it is taken.
  if (forecast::zone(R"({"utc_offset_seconds":86399.9})"sv) || forecast::zone(R"({"utc_offset_seconds":-86399.5})"sv)) return 16;
  if (forecast::zone(R"({"utc_offset_seconds":86399.4})"sv) != std::chrono::seconds{86399}) return 17;
  char text[256];
  const auto length = forecast::address(12'350'000, -250'000, text);
  if (!length) return 4;
  const std::string_view asked{text, *length};
  if (asked.find("latitude=12.35&longitude=-0.25&"sv) == asked.npos) return 5;
  char small[16];
  if (forecast::address(0, 0, small)) return 6;
  for (const auto check : {the_ends_are_weather, no_number_is_weather, nothing_beyond_the_ends_is_weather})
    if (const int failed = check()) return failed;
  std::puts("ok");
  return 0;
}
