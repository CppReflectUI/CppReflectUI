// The link to the wearer's calendar, a secret: whoever has it reads the calendar.

#pragma once

#include <cstddef>
#include <span>

namespace board {

inline constexpr std::size_t link_bytes = 513;  // with the closing zero

// Reads the kept link from the flash. Call it, and what keeps a link, from a task whose stack lies in the chip's own
// RAM: the flash cannot be read or written from another.
bool start_calendar_link();

// Keeps `link` in the board's NVS, not encrypted, or forgets the one it has when `link` is empty. A link that
// starts with webcal:// is kept as https://, and one of any other kind is not taken. The link is never written
// to the console.
void keep_the_calendar_link(const char* link);

// A copy of the kept link, or false when there is none. From any task.
bool read_the_calendar_link(std::span<char, link_bytes> into);

// Counts the links told since the start, so that a task sees a new one.
unsigned calendar_links_told();

}  // namespace board
