// A desk check of how the guidance is written.
#include "../guidance_words.hpp"

#include <cstdio>
#include <string_view>

using namespace std::chrono_literals;
using namespace std::string_view_literals;

namespace {

bool is(int far, std::string_view number, std::string_view unit) {
  const auto words = watch::in_words({far});
  return words.number == number && words.unit == unit;
}
bool rest(std::string_view clock, std::chrono::seconds time, int left, std::string_view says) {
  char text[40];
  watch::write_the_rest(clock, time, {left}, text);
  if (text == says) return true;
  std::puts(text);
  return false;
}

}  // namespace

int main() {
  if (!is(0, "0", "M") || !is(-7, "0", "M") || !is(4, "0", "M") || !is(5, "10", "M") ||
      !is(154, "150", "M"))
    return 1;
  if (!is(994, "990", "M") || !is(995, "1.0", "KM") || !is(1049, "1.0", "KM") ||
      !is(1050, "1.1", "KM"))
    return 2;
  if (!is(12'340, "12.3", "KM") || !is(2'000'000'000, "999.0", "KM")) return 3;
  if (!rest("10:09", 900s, 3100, "Arrive 10:24, 3.1 km") ||
      !rest("10:09", 901s, 420, "Arrive 10:25, 420 m"))
    return 4;
  if (!rest("23:50", 1200s, 1500, "Arrive 00:10, 1.5 km") ||
      !rest("23:59", 60s, 40, "Arrive 00:00, 40 m"))
    return 5;
  if (!rest("--:--", 900s, 3100, "3.1 km to go") || !rest("", 900s, 40, "40 m to go")) return 6;
  if (!rest("1:234", 1s, 40, "40 m to go") || !rest("10:0", 1s, 40, "40 m to go")) return 7;
  if (!rest("-1:05", 1s, 40, "40 m to go") || !rest("10-09", 1s, 40, "40 m to go")) return 8;
  for (auto k = watch::turn_kind::ahead; k <= watch::turn_kind::arrive;
       k      = static_cast<watch::turn_kind>(static_cast<int>(k) + 1))
    if (*watch::words_of(k) == 0) return 9;
  std::puts("ok");
  return 0;
}
