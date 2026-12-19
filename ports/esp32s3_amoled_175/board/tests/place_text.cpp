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
  std::puts("ok");
  return 0;
}
