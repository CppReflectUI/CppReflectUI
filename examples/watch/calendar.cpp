#include "calendar.hpp"

#include <algorithm>
#include <cstdio>

namespace watch {
namespace {

using std::chrono::days;
using std::chrono::local_days;
using std::chrono::local_seconds;
using std::chrono::minutes;
using namespace crui::units;

constexpr int minutes_an_hour = 60;
constexpr int most_hours      = 9999;

bool is_over(const appointment& a, local_seconds now) { return a.to <= now; }
bool runs(const appointment& a, local_seconds now) {
  return !a.whole_days && a.from <= now && now < a.to;
}

// Whether the entry touches the day. One with no length does so where it starts.
bool is_on(const appointment& a, local_days day) {
  return a.from < day + days{1} && (a.to > day || a.from >= day);
}

// 21 min, 2 h, or 1 h 51 min; nothing for no time.
struct span_text {
  char text[time_text_bytes - sizeof ", " - sizeof " left"]{};
};
span_text text_of(minutes long_) {
  span_text out;
  const auto h =
    static_cast<int>(std::clamp<long long>(long_.count() / minutes_an_hour, 0, most_hours));
  const auto m = static_cast<int>(std::max<long long>(long_.count() % minutes_an_hour, 0));
  if (h == 0 && m > 0) std::snprintf(out.text, sizeof out.text, "%d min", m);
  if (h > 0 && m == 0) std::snprintf(out.text, sizeof out.text, "%d h", h);
  if (h > 0 && m > 0) std::snprintf(out.text, sizeof out.text, "%d h %d min", h, m);
  return out;
}

// The start of an entry of this day, or the end of one that began before it.
void write_the_title(agenda_row& row, const appointment& a, local_days day) {
  const bool began_before = a.from < day;
  const auto shown        = began_before ? a.to : a.from;
  const std::chrono::hh_mm_ss at{
    std::chrono::floor<minutes>(shown - std::chrono::floor<days>(shown))
  };
  if (a.whole_days || (began_before && a.to >= day + days{1}))
    std::snprintf(row.title, sizeof row.title, "%s", a.title);
  else
    std::snprintf(
      row.title,
      sizeof row.title,
      "%s%02d:%02d %s",
      began_before ? "TO " : "",
      static_cast<int>(at.hours().count()),
      static_cast<int>(at.minutes().count()),
      a.title
    );
}

// `first`, the place, or both with a comma between.
void write_the_note(agenda_row& row, const char* first, const char* place) {
  const bool both = *first != 0 && *place != 0;
  std::snprintf(row.note, sizeof row.note, "%s%s%s", first, both ? ", " : "", place);
}

// The time that is left is counted up, so that a minute that has begun is one: 0 min left is never shown.
minutes left_until(local_seconds then, local_seconds now) {
  return std::chrono::ceil<minutes>(then - now);
}

crui::length passed_of(const appointment& a, local_seconds now) {
  return static_cast<int>(100 * (now - a.from) / (a.to - a.from)) * pct;
}

void say_what_runs(agenda_row& row, const appointment& a, local_seconds now) {
  char left[sizeof(span_text) + sizeof " left"];
  std::snprintf(left, sizeof left, "%s left", text_of(left_until(a.to, now)).text);
  write_the_note(row, left, a.place);
  row.waits  = false;
  row.passed = passed_of(a, now);
}

void say_what_comes(agenda_row& row, const appointment& a, local_seconds now) {
  char until[sizeof(span_text) + sizeof "in "];
  std::snprintf(until, sizeof until, "in %s", text_of(left_until(a.from, now)).text);
  write_the_note(row, until, a.place);
}

// Where it is, or how long it takes when it says no place.
void say_where(agenda_row& row, const appointment& a) {
  const span_text lasts = text_of(std::chrono::floor<minutes>(a.to - a.from));
  write_the_note(row, a.whole_days ? "all day" : *a.place != 0 ? "" : lasts.text, a.place);
}

void say_how_many_are_missing(agenda_row& row, int missing) {
  row = {.waits = true};
  std::snprintf(row.title, sizeof row.title, "%d MORE", missing);
  std::snprintf(row.note, sizeof row.note, "%s", "not shown on the watch");
}

// Writes the rows of a day one after the other.
struct day_writer {
  local_days day;
  local_seconds now;
  bool is_today       = std::chrono::floor<days>(now) == day;
  bool has_next       = false;  // the next entry of today is written
  bool is_found       = false;  // the row that matters now is
  std::size_t count   = 0;
  std::size_t matters = 0;

  bool is_next(const appointment& a) const {
    return is_today && !has_next && !a.whole_days && a.from > now;
  }

  void write(agenda_row& row, const appointment& a) {
    row = {.waits = true};
    write_the_title(row, a, day);
    row.over        = is_over(a, now);
    const bool next = is_next(a);
    if (runs(a, now))
      say_what_runs(row, a, now);
    else if (next)
      say_what_comes(row, a, now);
    else
      say_where(row, a);
    has_next = has_next || next;
    if (is_today && !is_found) matters = count;  // the last one, when all are over
    is_found = is_found || next || !row.waits;
    ++count;
  }
};

}  // namespace

agenda_rows write_the_rows(
  local_days day, local_seconds now, std::span<const appointment> entries, int not_shown,
  std::span<agenda_row> into
) {
  const auto of_day = [day](const appointment& a) {
    return is_on(a, day);
  };
  const auto all = static_cast<std::size_t>(std::ranges::count_if(entries, of_day));
  day_writer writer{.day = day, .now = now};
  const int missing       = writer.is_today ? not_shown : 0;
  const bool fits         = all + (missing > 0) <= into.size();
  const std::size_t shown = fits ? all : into.size() - 1;
  for (const appointment& a : entries)
    if (of_day(a) && writer.count < shown) writer.write(into[writer.count], a);
  if (fits && missing == 0) return {.count = shown, .now = writer.matters};
  say_how_many_are_missing(into[shown], missing + static_cast<int>(all - shown));
  return {.count = shown + 1, .now = writer.matters};
}

}  // namespace watch
