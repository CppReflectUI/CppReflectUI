// The board's clock: the time of day from a time server over Wi-Fi and from the iPhone, whichever comes first.

#pragma once

#include <chrono>
#include <optional>

namespace board {

// Asks a time server whenever the board comes online, and every hour while it is. Call it after start_phone()
// and start_net(). The system clock then holds the universal time.
bool start_clock();

// The local time in seconds since 1970, once the board knows it. A time server knows no zone, so its time
// counts once the iPhone or told_zone() told one; the board keeps the zone between starts. Call it from one
// task: it writes a new zone to the flash.
std::optional<std::chrono::seconds> local_time();

// How far the local time is ahead of the universal one, from a service that knows the place.
void told_zone(std::chrono::seconds ahead);

// The local time the iPhone says. For the phone's link.
void told_local(std::chrono::seconds local);

}  // namespace board
