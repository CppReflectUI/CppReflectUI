// How a frame is cut into the pieces the panel takes. Nothing here knows the board, so a desk checks it.

#pragma once

#include <algorithm>

namespace board {

// How many lines a piece that begins at line `y` may have, of the `wanted` ones, when the panel's controller
// goes on at a piece's first line after line `turns_at - 1`: a piece ends there or begins there.
constexpr int lines_of_a_part(int y, int wanted, int turns_at) {
  return y < turns_at ? std::min(wanted, turns_at - y) : wanted;
}

}  // namespace board
