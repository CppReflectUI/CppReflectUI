#pragma once

// The wearer's calendar: the platform tells its entries and the time, and the agenda shows what each
// says at that minute. What a row says is worked out here, with no screen, so that it is tested alone.

#include <crui/crui.hpp>

#include <chrono>
#include <cstddef>
#include <span>

namespace watch {

//! [told]
inline constexpr std::size_t calendar_text_bytes = 64;

// An entry of the calendar, in the time of the wearer's wall. One of whole days ends at the midnight
// after its last day.
struct appointment {
  std::chrono::local_seconds from{};
  std::chrono::local_seconds to{};
  bool whole_days = false;
  char title[calendar_text_bytes]{};
  char place[calendar_text_bytes]{};
};

enum class calendar_is {
  missing,            // the watch was told of no calendar
  awaited,            // there is one, and it was not read yet
  no_calendar_there,  // the link was asked, and gave none
  read
};

// The entries are copied, in the order of their start, and those that do not fit are counted with the
// `not_shown`: entries the platform had no room for or could not read. The agenda shows the day before
// today, today and the day after; a platform that tells a day more has tomorrow ready at midnight.
inline constexpr std::size_t most_appointments = 40;
void set_calendar(calendar_is is, std::span<const appointment> entries = {}, int not_shown = 0);

// The time on the wearer's wall. It may be told often: the agenda changes with the minute.
void set_wall_time(std::chrono::local_seconds now);

// Three invented days (sample_calendar.cpp), for a watch with no calendar.
void set_sample_calendar();
//! [told]

//! [rows]
inline constexpr std::size_t time_text_bytes = 40;  // beside a text of the calendar

// An entry as its row shows it at one minute.
struct agenda_row {
  char title[calendar_text_bytes + time_text_bytes]{};
  char note[calendar_text_bytes + time_text_bytes]{};
  crui::length passed{};  // how far the entry that runs has passed
  bool over   = false;
  bool waits  = false;  // it does not run: its row shows no bar
  bool chosen = false;
};

inline constexpr std::size_t rows_a_day = 16;

struct agenda_rows {
  std::size_t count = 0;
  std::size_t now   = 0;  // the row that matters now: what runs, or else what comes next
};

// Writes the rows of `day` as they stand at `now`. When there are more entries than rows, or `not_shown`
// says so, the last row says how many are missing.
agenda_rows write_the_rows(
  std::chrono::local_days day, std::chrono::local_seconds now, std::span<const appointment> entries,
  int not_shown, std::span<agenda_row> into
);
//! [rows]

}  // namespace watch
