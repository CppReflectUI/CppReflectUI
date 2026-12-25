// Whether the wearer looks at the watch, as the board's motion chip sees it.

#pragma once

#include <optional>

namespace board {

// The watch faces up, as on a wrist that is looked at; it is turned away, as on an arm that hangs; or it faces
// up and has not moved, as on a desk.
enum class wrist { looked_at, away, still };

// What the motion chip sees now. It reads the chip, so call it from one task, a few times a second, after
// start_steps(). Nothing when the chip does not answer.
std::optional<wrist> wrist_now();

// What a line of the console told the watch to take the wrist for ("a l", "a a", "a s"), until "a -": a tool that
// drives a board on a desk keeps the screen lit with it. Nothing when no line holds.
std::optional<wrist> wrist_told();

}  // namespace board
