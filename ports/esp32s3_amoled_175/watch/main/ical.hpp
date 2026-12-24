// The entries of a calendar file (iCalendar, RFC 5545) that fall on a few days. The file is taken in pieces and
// nothing of it is kept but those entries: a calendar's export holds years, and may be larger than the memory.
//
// The file is input from outside, so nothing in it is trusted: what cannot be read is left out and counted. It
// knows no board, so a host checks it (tests/ical.cpp) and a fuzzer reads it (fuzz/ical.cpp).

#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace ical {

// The time on the wearer's wall.
using std::chrono::local_days;
using std::chrono::local_seconds;

// The room of a text in UTF-8, with its closing zero.
inline constexpr std::size_t text_bytes = 96;
using text = std::array<char, text_bytes>;

struct entry {
  local_seconds from{};
  local_seconds to{};
  bool whole_days = false;
  text title{};
  text place{};
};

// The days that are read, from the first one on, and how far the wearer's time is ahead of the universal time.
struct asked_days {
  local_days first{};
  int count = 1;
  std::chrono::seconds ahead{};
  // The time on that wall now. A zone of the file whose clock says the same is the wearer's own, and tells when
  // their clock changes; without one the offset stays as it is.
  local_seconds now{};
};

struct result {
  std::size_t entries  = 0;  // read, sorted by their start
  std::size_t left_out = 0;  // for which there was no room
  std::size_t not_read = 0;  // with a time or a rule that this reader does not know
  bool complete        = false;  // the file came to its end
};

namespace detail {

struct property;

// The day-to-day part of a rule. A list that is empty restricts nothing.
struct rule {
  enum class every : std::uint8_t { none, day, week, month, year };
  struct weekday {
    std::int8_t nth;  // of the month, from its end when negative; 0 is each
    std::uint8_t day;  // 0 is Sunday
  };
  every freq         = every::none;
  int interval       = 1;
  int count          = 0;  // 0 is without end
  int position       = 0;  // BYSETPOS
  unsigned week_from = 1;  // WKST
  std::uint16_t months = 0;  // a bit for each, January the first
  std::array<std::int8_t, 31> month_days{};
  std::size_t month_day_count = 0;
  std::array<weekday, 14> weekdays{};
  std::size_t weekday_count = 0;
};

// A time as it is written: on the wall of a zone, universal, or on the wall wherever the reader is.
struct moment {
  enum class kind : std::uint8_t { none, date, wall, universal } is = kind::none;
  local_seconds at{};
  std::uint32_t zone = 0;  // the hash of its TZID; 0 is none
};

struct event {
  std::uint32_t uid = 0;
  moment from{}, to{}, replaces{}, until{};
  std::chrono::seconds lasts{-1};
  rule repeats{};
  std::array<local_seconds, 16> except{};  // on the wearer's wall, near the days that are read
  std::size_t except_count = 0;
  bool cancelled = false;
  bool unknown   = false;  // something of it was not understood
  text title{};
  text place{};
};

// The changes of a zone's clock that matter for the days that are read: the newest ones.
struct zone {
  struct change {
    local_seconds at = local_seconds::min();
    std::chrono::seconds ahead{};
  };
  std::uint32_t name = 0;
  std::array<change, 4> changes{};  // the newest first
};

// One STANDARD or DAYLIGHT of a zone while it is read.
struct change_rule {
  moment from{}, until{};
  std::chrono::seconds ahead{};
  rule repeats{};
};

}  // namespace detail

class reader {
 public:
  // Reads into `room`, which must live as long as the reader.
  reader(asked_days which, std::span<entry> room) : days_{which}, room_{room} {}

  // The next piece of the file, cut anywhere.
  void take(std::string_view piece);
  // After the last piece: sorts what was read and says how it went.
  result finish();

 private:
  enum class part : std::uint8_t { outside, event, zone, change, other };

  void put_in_the_line(char c);
  void end_of_line();
  void line(std::string_view whole);
  void begins(std::string_view what);
  void begins_in_the_zone(std::string_view what);
  void ends(std::string_view what);
  void of_event(const detail::property& p);
  void of_change(const detail::property& p);
  void add_exceptions(const detail::property& p);
  void add_change();
  void note_change(local_seconds at, std::chrono::seconds ahead);
  void add_event();
  void replace();
  bool may_walk(const detail::rule& r, std::chrono::local_days from, std::chrono::local_days to);
  void add_repeats(std::chrono::seconds lasts);
  void add_counted(std::chrono::seconds lasts);
  void add_on(local_days day, std::chrono::seconds lasts);
  bool is_past_its_end(local_seconds from) const;
  bool may_be_seen() const;
  void put(local_seconds from, local_seconds to);
  void drop_the_replaced();
  std::span<const detail::zone> known_zones() const { return std::span{zones_}.first(zone_count_); }
  const detail::zone* my_zone() const;
  local_seconds on_my_wall(detail::moment m) const;
  bool is_near(local_seconds at) const;
  local_seconds first_second() const { return days_.first; }
  local_seconds end_second() const { return days_.first + std::chrono::days{days_.count}; }

  asked_days days_;
  std::span<entry> room_;
  result result_{};

  static constexpr std::size_t longest_line = 1024;  // what is longer is no line that is read here: it is cut
  std::array<char, longest_line> line_{};
  std::size_t line_bytes_ = 0;
  bool line_cut_          = false;
  bool line_ended_        = false;  // and may still go on: a line that begins with a blank continues the last one

  part in_        = part::outside;
  int inside_     = 0;  // parts within the part that is read, such as the alarm of an event
  detail::event event_{};
  detail::change_rule change_{};
  std::array<detail::zone, 12> zones_{};
  std::size_t zone_count_ = 0;

  // An entry that was moved or changed on its own replaces the one the rule gives.
  struct occurrence {
    std::uint32_t uid;
    local_seconds from;
  };
  std::array<occurrence, 48> replaced_{};
  std::size_t replaced_count_ = 0;
  static constexpr std::size_t most_entries = 64;
  std::array<occurrence, most_entries> of_rule_{};  // of each entry in the room; uid 0 for one no rule gave
  // The days that rules may still be asked about, in the whole file: a file made to waste time ends here.
  int steps_left_ = 1'000'000;
};

}  // namespace ical
