// The link to the iPhone: Bluetooth LE, from which the watch takes the time of day.

#pragma once

#include <cstddef>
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

// How much of a notification the watch asks for, in bytes of UTF-8.
inline constexpr std::size_t phone_title_bytes = 40;
inline constexpr std::size_t phone_text_bytes  = 200;
inline constexpr std::size_t phone_app_bytes   = 24;  // the display name of the app that sent it
inline constexpr std::size_t phone_appid_bytes = 64;  // its identifier, as the phone names it

// The newest notification of the phone. `sequence` grows at each change, and `there` is false once the phone has
// taken it away. The texts are as the phone wrote them, and may end inside a character.
struct phone_message {
  bool there                        = false;
  std::uint32_t sequence            = 0;
  std::uint32_t id                  = 0;
  std::uint8_t category             = 0;
  char app[phone_app_bytes + 1]     = {};  // empty until the phone has named the app
  char title[phone_title_bytes + 1] = {};
  char text[phone_text_bytes + 1]   = {};
};

phone_message phone_newest_message();

// Asks the phone to clear the newest notification. It does so only where the notification allows that.
void phone_dismiss_message();

}  // namespace board
