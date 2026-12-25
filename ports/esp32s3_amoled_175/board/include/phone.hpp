// The link to the iPhone: Bluetooth LE, from which the watch takes the time of day.

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace board {

// Starts advertising as "ReflectWatch". Once the iPhone is paired and connected, the board's clock
// (clock.hpp) knows its local time; a new pairing asks for a code, which phone_pairing_code() says. A link that was
// paired without the code is ended. False when Bluetooth did not start.
bool start_phone();

// Whether the watch has a link to the phone at all: off ends the link that stands and stops advertising, and on
// advertises again. The pairing is kept. It may be said before start_phone().
void let_the_phone_in(bool in);

// Gives up the keys of every paired phone and ends the link. The one way to pair anew: a phone
// that is paired and asks for a new pairing is refused, since anything can say it is that phone.
// The iPhone has to forget the watch too (Settings, Bluetooth) before it pairs again.
void phone_forget();

// The code to type on the iPhone while it pairs, and nothing otherwise.
std::optional<std::uint32_t> phone_pairing_code();

// How much of a notification the watch asks for, in bytes of UTF-8.
inline constexpr std::size_t phone_title_bytes = 40;
inline constexpr std::size_t phone_text_bytes  = 200;
inline constexpr std::size_t phone_app_bytes   = 24;  // the display name of the app that sent it
inline constexpr std::size_t phone_appid_bytes = 64;  // its identifier, as the phone names it

// A notification the phone has. The texts are as the phone wrote them, and may end inside a character.
struct phone_message {
  std::uint32_t id                  = 0;
  std::uint8_t category             = 0;
  char app[phone_app_bytes + 1]     = {};  // empty when the phone did not name the app
  char title[phone_title_bytes + 1] = {};
  char text[phone_text_bytes + 1]   = {};
};

// What the phone said of its notifications, in the order it said it: one is there (`arrived` when it came just now
// or is the newest of those from before the watch connected, which the watch shows at once), or it has gone.
struct phone_event {
  enum class kind : std::uint8_t { there, arrived, gone };
  kind what = kind::gone;
  phone_message message;  // of one that has gone, only the id
};

// The next thing the phone said that the watch has not taken yet. The board keeps the newest
// `phone_events_kept`; older ones are lost when the watch does not ask in time.
inline constexpr std::size_t phone_events_kept = 12;
std::optional<phone_event> phone_next_event();

// Asks the phone to clear a notification. It does so only where the notification allows that.
void phone_dismiss_message(std::uint32_t id);

}  // namespace board
