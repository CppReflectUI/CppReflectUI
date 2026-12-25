// What the pull on the motion chip says about the wrist. Nothing here knows the board, so a desk checks it.
// The numbers were measured on the watch (docs/research/watch-live-data.md, "The wrist").

#pragma once

#include "wrist.hpp"

#include <cstdlib>

namespace board {

// The pull along the chip's three axes, in thousandths of g. Across the glass it is about -1000 when the glass
// faces the sky and about +800 when it faces the floor.
struct pull {
  int x, y, z;
};

// Measured: looked at on a wrist about -1090, flat on a desk -1158, on an arm that hangs about -200, glass down
// +785. Between the two limits the wrist stays what it was, so an arm that swings does not flicker.
inline constexpr int faces_up_under   = -700;
inline constexpr int turned_away_over = -450;
// At rest an axis wanders by 3 between two reads. A wrist that is looked at moves by more than this.
inline constexpr int moved_by = 30;
// So many reads without a move make a watch that lies: one second at five reads a second.
inline constexpr int reads_at_rest = 5;

class wrist_seen {
public:
  constexpr wrist read(pull now) {
    if (now.z < faces_up_under) up_ = true;
    if (now.z > turned_away_over) up_ = false;
    if (moved(now)) from_ = now, quiet_ = 0;
    else if (quiet_ < reads_at_rest) ++quiet_;
    if (!up_) return wrist::away;
    return quiet_ == reads_at_rest ? wrist::still : wrist::looked_at;
  }

private:
  constexpr bool moved(pull now) const {
    const auto far = [](int a, int b) { return (a > b ? a - b : b - a) > moved_by; };
    return far(now.x, from_.x) || far(now.y, from_.y) || far(now.z, from_.z);
  }

  pull from_{};
  int quiet_ = 0;
  bool up_   = true;
};

}  // namespace board
