#pragma once

// The messages the phone still has, newest first, and the one that is open. The platform adds a
// message when the phone tells of it and takes it away when the phone clears it; the wearer opens
// one from the list and dismisses it, which the platform tells the phone.

#include "state.hpp"

#include <crui/crui.hpp>
#include <crui/list.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>

namespace watch {

//! [messages]
// The phone's number of a message. No message has 0.
struct message_id {
  std::uint32_t value;
};

inline constexpr std::size_t message_kind_bytes = 25;
inline constexpr std::size_t message_text_bytes = 241;

struct message {
  message_id id;  // names the row
  char kind[message_kind_bytes];
  char title[message_text_bytes];
  char text[message_text_bytes];
};

// The watch keeps the newest eight: a ninth pushes the oldest out.
inline constexpr std::size_t most_messages = 8;
inline constinit crui::list<message, most_messages> messages;
//! [messages]

// The open message, as its screen shows it.
inline constinit crui::state<const char*> message_kind{""};
inline constinit crui::state<const char*> message_title{""};
inline constinit crui::state<const char*> message_text{""};

// Closes the open message, also when another screen lies over it. It stays in the list.
void put_message_away();

// Where `id` stands in the list, if it is there.
std::optional<std::size_t> place_of(message_id id);

// Puts a message first in the list, or writes it anew where it stands. `at_once` shows it over the
// open screen, as a message that has just arrived is.
void receive(const message& m, bool at_once);

// The phone has cleared a message: it leaves the list, and the screen if it is the open one.
void clear_message(message_id id);

// Shows a message of the list over the open screen.
void open_message(message_id id);

// The wearer dismissed the open message: it leaves the list, and the platform tells the phone.
void dismiss_the_open_message();

// Three messages to start with, for a watch with no phone.
void receive_samples();

// The next message the wearer dismissed that the platform has not taken yet.
std::optional<message_id> take_a_dismissal();

}  // namespace watch
