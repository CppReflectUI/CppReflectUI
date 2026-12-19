#include "messages.hpp"

#include <array>
#include <cstring>

namespace watch {
namespace {

// The open message is a copy: its screen still shows it while it slides away, after the row has
// gone from the list.
constinit message open_copy{};

// The dismissals the platform has not taken yet. The list holds no more messages than this, and a
// dismissed one leaves the list, so it never overflows.
constinit std::array<message_id, most_messages> waiting{};
constinit std::size_t waiting_count = 0;

// The screen a message was opened from, which putting it away goes back to.
constinit screen before_message{screen::applications};

void show(const message& m) {
  open_copy     = m;
  message_kind  = open_copy.kind;
  message_title = open_copy.title;
  message_text  = open_copy.text;
  if (current.get() == screen::notification) return;
  before_message = current.get();
  current        = screen::notification;
}

}  // namespace

void put_message_away() {
  if (current.get() != screen::notification) return;
  current = before_message;
}

std::optional<std::size_t> place_of(message_id id) {
  for (std::size_t at = 0; at < messages.size(); ++at)
    if (messages[at].id.value == id.value) return at;
  return std::nullopt;
}

void receive(const message& m, bool at_once) {
  if (const auto at = place_of(m.id)) {
    messages.update(*at, [&](message& row) { row = m; });
  } else {
    if (messages.size() == most_messages) messages.erase(most_messages - 1);
    if (!messages.insert(0, m)) return;  // no memory for its row: the message is not shown
  }
  if (!at_once || !popups_on.get()) return;
  chime_waits = true;
  show(m);
}

void clear_message(message_id id) {
  if (open_copy.id.value == id.value) put_message_away();
  if (const auto at = place_of(id)) messages.erase(*at);
}

void open_message(message_id id) {
  if (const auto at = place_of(id)) show(messages[*at]);
}

void dismiss_the_open_message() {
  const message_id id = open_copy.id;
  if (waiting_count < waiting.size()) waiting[waiting_count++] = id;
  clear_message(id);
}

void receive_samples() {
  static constexpr message samples[] = {
    {{1}, "MESSAGES", "ANNA", "Running ten minutes late, start without me."},
    {{2}, "CALENDAR", "REVIEW", "Starts in 15 minutes, room 2."},
    {{3}, "MAIL", "Build 412 passed", "All checks passed on main."},
  };
  for (const message& m : samples) receive(m, false);
}

std::optional<message_id> take_a_dismissal() {
  if (waiting_count == 0) return std::nullopt;
  return waiting[--waiting_count];
}

}  // namespace watch
