// The wearer's calendar, fetched from the link the board keeps while it is online.

#pragma once

#include <chrono>
#include <optional>

// Starts the task that fetches: at once when a link is told, after midnight, and twice an hour. It says on the
// console how many entries it read, and nothing of what they say or of the link.
void follow_the_calendar();

// Tells the task the time on the wearer's wall, once it is known, and the agenda what was fetched. For the task that draws.
void show_the_calendar(std::optional<std::chrono::seconds> local);
