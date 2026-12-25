// The power chip of the board: how full the battery is.

#pragma once

#include <cstdint>
#include <optional>

namespace board {

struct battery_state {
  std::uint8_t percent;
  bool charging;
};

// Finds the power chip and limits the charge to 300 mA and 4.2 V: for one lithium polymer cell of 600 mAh or more.
// The chip sits on the touch chip's bus, so call it after the panel is made.
// False when it does not answer: battery_now() then has nothing to say.
bool start_power();

// Asks the chip. Nothing without a battery, or when the chip does not answer.
std::optional<battery_state> battery_now();

// Takes the power off everything the chip feeds and gives it back, as pulling the plug does: the watch starts anew,
// and so do the panel, the receiver and the other chips, which a restart of the processor alone leaves as they are.
// False when the power chip did not take it; when it did, the power may go before the call returns.
bool restart_the_power();

}  // namespace board
