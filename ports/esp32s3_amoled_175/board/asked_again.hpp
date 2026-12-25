// Asking a chip again that did not take a transfer. Nothing here knows the board, so a desk checks it.

#pragma once

#include <concepts>

namespace board {

// Calls `transfer` until it says that it went through, `most` times at most.
// Says which try went through, counted from 1, or 0 when none did.
template <std::predicate Transfer>
constexpr int tries_until(int most, Transfer&& transfer) {
  for (int tries = 1; tries <= most; ++tries)
    if (transfer()) return tries;
  return 0;
}

}  // namespace board
