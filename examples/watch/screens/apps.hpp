#pragma once

// The applications of the launcher: where each stands on the grid, and the screen it opens.

#include "../design/design.hpp"
#include "../state.hpp"

#include <array>

namespace watch {

//! [apps]
// The applications in reading order: a row of five, a row of four that stands half a tile aside, as
// bricks do, and a row of five again. Every one opens a screen.
enum app : int {
  mail,
  map,
  music,
  dates,
  sky,
  timer,
  stopwatch,
  alarm,
  torch,
  breath,
  water,
  dice,
  sums,
  about
};

inline constexpr std::array opens{
  screen::messages,
  screen::navigation,
  screen::media,
  screen::agenda,
  screen::weather,
  screen::timer,
  screen::stopwatch,
  screen::alarm,
  screen::torch,
  screen::breath,
  screen::water,
  screen::dice,
  screen::sums,
  screen::about,
};

inline constexpr int last_app = static_cast<int>(opens.size()) - 1;

// The launcher opens with this one at the centre: it stands in the middle row.
inline constexpr int first_choice = stopwatch;

inline constexpr int long_row  = 5;
inline constexpr int short_row = long_row - 1;
inline constexpr int row_pair  = long_row + short_row;

constexpr int app_row(int at) { return at / row_pair * 2 + (at % row_pair >= long_row ? 1 : 0); }
constexpr int app_column(int at) {
  const int in_pair = at % row_pair;
  return in_pair >= long_row ? in_pair - long_row : in_pair;
}

// Where an application stands on the grid, in pixels from the first one. A short row stands half
// a tile aside, so that a tile has six neighbours at nearly one distance.
inline constexpr int pitch = tok.layout.pitch->raw();
constexpr int grid_x(int at) { return app_column(at) * pitch + app_row(at) % 2 * pitch / 2; }
constexpr int grid_y(int at) { return app_row(at) * pitch; }
//! [apps]

}  // namespace watch
