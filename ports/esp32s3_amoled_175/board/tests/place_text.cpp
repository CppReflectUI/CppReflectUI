// A host check of the sentence reader with invented places.
#include "place.hpp"
#include <cstdio>
int main() {
  using board::place;
  board::read_sentence("$GNRMC,1,2,3");
  if (board::where()) return 1;
  board::read_sentence("$GNGGA,120000.000,1230.0000,N,04515.0000,W,1,09,0.9,10.0,M,0.0,M,,*00");
  const auto at = board::where();
  if (!at || at->latitude != 12'500'000 || at->longitude != -45'250'000 || board::satellites() != 9) return 2;
  board::read_sentence("$GPGGA,120001.000,,,,,0,00,,,M,,M,,*00");
  if (board::where() || board::satellites() != 0) return 3;
  board::read_sentence("$GNGGA,1,0130.0000,S,00030.0000,E,1,05");
  const auto south = board::where();
  if (!south || south->latitude != -1'500'000 || south->longitude != 500'000) return 4;
  board::read_sentence("$GNGGA,short");
  // Satellites are counted from one report to the next, with a fix or without: two have a signal here.
  board::read_sentence("$GPGSV,2,1,05,01,40,083,41,02,17,308,,03,07,344,22,04,11,020,*70");
  board::read_sentence("$GPGSV,2,2,05,05,22,228,00*4B");
  if (board::heard() != 0) return 5;
  board::read_sentence("$GNGGA,120002.000,,,,,0,00,,,M,,M,,*00");
  if (board::heard() != 2) return 6;
  const board::listed one = board::listed_in("$GPGSV,1,1,01,09,05,100,31*40");
  if (one.expected != 1 || one.heard != 1 || one.strongest != 31) return 7;
  // Without a fix the place shown is the one that was restored.
  if (board::last_place()) return 8;
  board::restore({1'000'000, -2'000'000});
  if (board::where() || board::last_place() != board::place{1'000'000, -2'000'000}) return 9;
  using namespace std::chrono_literals;
  const std::optional<place> kept{place{1'000'000, 1'000'000}};
  static_assert(board::worth_keeping(std::nullopt, {0, 0}, 0s));
  if (!board::worth_keeping(kept, {1'000'450, 1'000'000}, 5min)) return 10;
  if (!board::worth_keeping(kept, {1'000'000, 999'550}, 5min)) return 11;
  if (board::worth_keeping(kept, {1'000'449, 1'000'000}, 1h)) return 12;
  if (board::worth_keeping(kept, {2'000'000, 1'000'000}, 299s)) return 13;
  std::puts("ok");
  return 0;
}
