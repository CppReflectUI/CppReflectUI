// The link to the iPhone: Bluetooth LE, from which the watch takes the time of day.

#pragma once

#include <cstdint>
#include <optional>

namespace board {

// Starts advertising as "ReflectWatch". Once the iPhone is paired and connected, the system clock holds its
// local time; a new pairing asks for a code, which phone_pairing_code() says.
void start_phone();

// Whether the iPhone has said the time since the board started.
bool phone_told_the_time();

// The code to type on the iPhone while it pairs, and nothing otherwise.
std::optional<std::uint32_t> phone_pairing_code();

}  // namespace board
