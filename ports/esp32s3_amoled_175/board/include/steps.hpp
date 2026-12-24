// The steps the wearer walks, counted by the board's motion chip.

#pragma once

#include <optional>

namespace board {

// Finds the motion chip on the touch chip's bus and starts its step counter, so call it after the panel is made.
// False when it does not answer: steps_today() then has nothing to say.
bool start_steps();

// The steps of today, and before the board knows the day the steps since its start. It reads the chip, and now and
// then keeps the count in the flash: call it from one task, about once a second. Nothing when the chip does not
// answer.
std::optional<int> steps_today();

}  // namespace board
