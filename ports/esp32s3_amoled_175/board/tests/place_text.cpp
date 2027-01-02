// A host check of the sentence reader with invented places.
#include "place.hpp"
#include <cstdio>

namespace {

using board::place;

// Each check below gives 0, or the number that this program ends with when the check fails.

// A report with a fix whose place is none on the earth, or no number, changes nothing.
int no_place_changes_nothing() {
  board::read_sentence("$GNGGA,120000.000,1230.0000,N,04515.0000,W,1,09,0.9,10.0,M,0.0,M,,*00");
  const auto before = board::where();
  if (before != place{12'500'000, -45'250'000}) return 14;
  for (const char* line :
       {"$GNGGA,1,9999.0000,N,04515.0000,W,1,05", "$GNGGA,1,1230.0000,N,99999.0000,E,1,05",
        "$GNGGA,1,9000.0001,N,04515.0000,W,1,05", "$GNGGA,1,1230.0000,N,18000.0001,E,1,05",
        "$GNGGA,1,nan,N,04515.0000,W,1,05", "$GNGGA,1,1230.0000,N,inf,W,1,05", "$GNGGA,1,1e30,N,1e300,E,1,05",
        "$GNGGA,1,,N,,W,1,05", "$GNGGA,1,1260.0000,N,04515.0000,W,1,05", "$GNGGA,1,-1230.0000,N,04515.0000,W,1,05",
        "$GNGGA,1,-1270.0000,N,04515.0000,W,1,05", "$GNGGA,1,1230.0000,N,-04530.0000,W,1,05"}) {
    board::read_sentence(line);
    if (board::where() != before || board::satellites() != 9) return 15;
  }
  return 0;
}

int the_farthest_places_are_places() {
  board::read_sentence("$GNGGA,1,9000.0000,S,18000.0000,W,1,99");
  if (board::where() != place{-board::most_north, -board::most_east} || board::satellites() != board::most_counted)
    return 16;
  return 0;
}

// A field that holds no count of two digits counts as none: in a report, and in a list of satellites.
int a_report_counts_two_digits() {
  board::read_sentence("$GNGGA,1,1230.0,N,04515.0,W,1,-7");
  if (board::satellites() != 0) return 17;
  board::read_sentence("$GNGGA,1,1230.0,N,04515.0,W,1,99999999999999999999");
  if (board::satellites() != 0) return 18;
  return 0;
}

int a_list_counts_two_digits() {
  const board::listed wild = board::listed_in("$GPGSV,1,1,-3,09,05,100,2147483647*40");
  if (wild.expected != 0 || wild.heard != 0 || wild.strongest != 0) return 19;
  const board::listed past = board::listed_in("$GPGSV,1,1,100,09,05,100,100*40");
  if (past.expected != 0 || past.heard != 0 || past.strongest != 0) return 20;
  return 0;
}

}  // namespace

int main() {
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
  for (const auto check : {no_place_changes_nothing, the_farthest_places_are_places, a_report_counts_two_digits,
                           a_list_counts_two_digits})
    if (const int failed = check()) return failed;
  std::puts("ok");
  return 0;
}
