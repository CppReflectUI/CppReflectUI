// The pieces of a frame for a panel whose controller starts a piece again after one of its lines.

#include "panel_parts.hpp"

#include <cstdio>

namespace {

using board::lines_of_a_part;

constexpr int lines = 466, turns_at = 458, a_part = 20;

// Whether a frame cut into parts of at most `most` lines covers every line once and no part crosses the line.
constexpr bool cut_well(int first, int count, int most) {
  int y = first;
  while (y < first + count) {
    const int part = lines_of_a_part(y, std::min(most, first + count - y), turns_at);
    if (part <= 0 || (y < turns_at && y + part > turns_at)) return false;
    y += part;
  }
  return y == first + count;
}

static_assert(cut_well(0, lines, a_part));
static_assert(cut_well(440, 26, a_part));
static_assert(cut_well(456, 4, a_part));
static_assert(cut_well(0, lines, 2));

// The part that would cross ends at the line, and the next begins there with all it wanted.
static_assert(lines_of_a_part(440, a_part, turns_at) == 18);
static_assert(lines_of_a_part(turns_at - 2, a_part, turns_at) == 2);
static_assert(lines_of_a_part(turns_at, 8, turns_at) == 8);
static_assert(lines_of_a_part(turns_at + 2, 6, turns_at) == 6);
// A part that ends before the line, or at it, is left whole.
static_assert(lines_of_a_part(0, a_part, turns_at) == a_part);
static_assert(lines_of_a_part(438, a_part, turns_at) == a_part);

}  // namespace

int main(int argc, char**) {
  if (!cut_well(argc - 1, lines, a_part)) return 1;
  if (lines_of_a_part(439 + argc, a_part, turns_at) != 18) return 2;
  std::puts("ok");
  return 0;
}
