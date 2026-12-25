// A chip that refuses a transfer is asked again, a fixed number of times.

#include "asked_again.hpp"

#include <cstdio>

namespace {

using board::tries_until;

// A chip that takes the transfer numbered `takes`, counted from 1, and counts how often it was asked.
struct chip {
  int takes;
  int asked = 0;
  constexpr bool operator()() { return ++asked == takes; }
};

constexpr int asked_of(int most, int takes) {
  chip one{takes};
  tries_until(most, one);
  return one.asked;
}

constexpr int most = 20;

static_assert(tries_until(most, chip{1}) == 1, "a chip that takes the first transfer is asked once");
static_assert(tries_until(most, chip{3}) == 3, "the try that went through is said");
static_assert(tries_until(most, chip{most}) == most, "the last try still counts");
static_assert(tries_until(most, chip{most + 1}) == 0, "a chip that takes none is given up");
static_assert(asked_of(most, 3) == 3, "nothing is asked after the transfer went through");
static_assert(asked_of(most, most + 1) == most, "a silent chip is asked no more often than allowed");
static_assert(tries_until(0, chip{1}) == 0, "no try at all takes nothing");

}  // namespace

int main(int argc, char**) {
  chip slow{argc + 1};
  if (tries_until(most, slow) != argc + 1 || slow.asked != argc + 1) return 1;
  chip silent{most + argc};
  if (tries_until(most, silent) != 0 || silent.asked != most) return 2;
  std::puts("ok");
  return 0;
}
