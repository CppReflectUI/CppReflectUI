// What the motion chip's pull says about the wrist, with the pulls measured on the watch.

#include "wrist_seen.hpp"

#include <cstdio>

namespace {

using board::pull;
using board::wrist;
using board::wrist_seen;

constexpr pull on_the_wrist{90, 200, -1090}, on_a_desk{-23, -40, -1158}, arm_down{60, -1100, -200}, glass_down{-270, -400, 785};

constexpr wrist after(wrist_seen seen, pull at, int reads) {
  wrist last{};
  for (int i = 0; i < reads; ++i) last = seen.read(at);
  return last;
}

// A raised wrist is looked at from the first read, and an arm that hangs or a glass that faces the floor is away.
static_assert(after({}, on_the_wrist, 1) == wrist::looked_at);
static_assert(after({}, arm_down, 1) == wrist::away);
static_assert(after({}, glass_down, 1) == wrist::away);

// A watch that does not move for the reads of a second lies still, and not one read before.
static_assert(after({}, on_a_desk, board::reads_at_rest) == wrist::looked_at);
static_assert(after({}, on_a_desk, board::reads_at_rest + 1) == wrist::still);

// An arm that hangs is away however still it hangs.
static_assert(after({}, arm_down, 3 * board::reads_at_rest) == wrist::away);

// Between the two limits the wrist stays what it was.
constexpr pull between{0, -700, (board::faces_up_under + board::turned_away_over) / 2};
constexpr wrist from(pull first, pull then) {
  wrist_seen seen;
  seen.read(first);
  return seen.read(then);
}
static_assert(from(on_the_wrist, between) == wrist::looked_at);
static_assert(from(arm_down, between) == wrist::away);

// The limits themselves change nothing: only a pull past one does.
static_assert(from(arm_down, {0, 0, board::faces_up_under}) == wrist::away);
static_assert(from(arm_down, {0, 0, board::faces_up_under - 1}) == wrist::looked_at);
static_assert(from(on_the_wrist, {0, 0, board::turned_away_over}) == wrist::looked_at);
static_assert(from(on_the_wrist, {0, 0, board::turned_away_over + 1}) == wrist::away);

// A move of more than the limit along any axis ends the stillness; the chip's own noise does not.
constexpr wrist still_then(pull moved_to) {
  wrist_seen seen;
  for (int i = 0; i <= board::reads_at_rest; ++i) seen.read(on_a_desk);
  return seen.read(moved_to);
}
static_assert(still_then({on_a_desk.x + board::moved_by, on_a_desk.y, on_a_desk.z}) == wrist::still);
static_assert(still_then({on_a_desk.x + board::moved_by + 1, on_a_desk.y, on_a_desk.z}) == wrist::looked_at);
static_assert(still_then({on_a_desk.x, on_a_desk.y - board::moved_by - 1, on_a_desk.z}) == wrist::looked_at);
static_assert(still_then({on_a_desk.x, on_a_desk.y, on_a_desk.z - board::moved_by - 1}) == wrist::looked_at);

// A slow drift is no move until it has left the place of the last move by the limit.
constexpr wrist drifted(int step, int reads) {
  wrist_seen seen;
  wrist last{};
  for (int i = 0; i < reads; ++i) last = seen.read({on_a_desk.x + i * step, on_a_desk.y, on_a_desk.z});
  return last;
}
static_assert(drifted(3, board::reads_at_rest + 1) == wrist::still);

}  // namespace

// The same at run time, with values the compiler does not fold.
int main(int argc, char**) {
  wrist_seen seen;
  const pull desk{on_a_desk.x * argc, on_a_desk.y, on_a_desk.z};
  for (int i = 0; i < board::reads_at_rest; ++i)
    if (seen.read(desk) != wrist::looked_at) return 1;
  if (seen.read(desk) != wrist::still) return 2;
  if (seen.read({arm_down.x * argc, arm_down.y, arm_down.z}) != wrist::away) return 3;
  if (seen.read({on_the_wrist.x * argc, on_the_wrist.y, on_the_wrist.z}) != wrist::looked_at) return 4;
  std::puts("ok");
  return 0;
}
