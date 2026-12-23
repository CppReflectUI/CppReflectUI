// A desk check of the forecast's reader and its address, with invented places and an invented answer.
#include "forecast.hpp"

#include <cstdio>
#include <string_view>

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
  char text[256];
  const auto length = forecast::address(12'350'000, -250'000, text);
  if (!length) return 4;
  const std::string_view asked{text, *length};
  if (asked.find("latitude=12.35&longitude=-0.25&"sv) == asked.npos) return 5;
  char small[16];
  if (forecast::address(0, 0, small)) return 6;
  std::puts("ok");
  return 0;
}
