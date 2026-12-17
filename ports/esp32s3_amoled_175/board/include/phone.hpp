// The link to the iPhone: Bluetooth LE, from which the watch takes the time of day.

#pragma once

namespace board {

// Starts advertising as "ReflectWatch". Once the iPhone is paired and connected, the system clock holds its
// local time; a new pairing asks for a code, which is printed on the console.
void start_phone();

// Whether the iPhone has said the time since the board started.
bool phone_told_the_time();

}  // namespace board
