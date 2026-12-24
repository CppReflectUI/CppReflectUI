// What a row of the agenda says at a given minute.
#include "../calendar.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace std::chrono_literals;
using namespace std::string_view_literals;
using std::chrono::days;
using std::chrono::local_days;
using std::chrono::local_seconds;
using watch::agenda_row;
using watch::appointment;

void check(bool holds, const char* what) {
  if (holds) return;
  std::printf("FAIL: %s\n", what);
  std::exit(1);
}

constexpr local_days thursday{std::chrono::year{2026} / 12 / 10};

appointment of(local_seconds from, local_seconds to, const char* title, const char* place = "") {
  appointment a{.from = from, .to = to};
  std::snprintf(a.title, sizeof a.title, "%s", title);
  std::snprintf(a.place, sizeof a.place, "%s", place);
  return a;
}

struct written {
  std::array<agenda_row, watch::rows_a_day> rows;
  watch::agenda_rows how;
  bool says(std::size_t row, std::string_view title, std::string_view note) const {
    if (row < how.count && title == rows[row].title && note == rows[row].note) return true;
    std::printf("row %zu of %zu: '%s' / '%s'\n", row, how.count, rows[row].title, rows[row].note);
    return false;
  }
};

written at(
  local_seconds now, const std::vector<appointment>& all, local_days day = thursday,
  int not_shown = 0
) {
  written out{};
  out.how = watch::write_the_rows(day, now, all, not_shown, out.rows);
  return out;
}

const std::vector<appointment> a_day{
  of(thursday + 7h, thursday + 8h, "Swim"),
  of(thursday + 9h + 30min, thursday + 10h + 30min, "Stand-up", "room 1"),
  of(thursday + 12h, thursday + 12h + 45min, "Lunch"),
  of(thursday + 13h + 30min, thursday + 14h + 30min, "Dentist", "High Street"),
  of(thursday + 15h, thursday + 16h + 30min, "Review"),
};

void a_day_as_it_passes() {
  const written w = at(thursday + 10h + 9min, a_day);
  check(w.how.count == 5 && w.how.now == 1, "what runs matters now");
  check(w.says(0, "07:00 Swim", "1 h") && w.rows[0].over && w.rows[0].waits, "one that is over");
  check(w.says(1, "09:30 Stand-up", "21 min left, room 1"), "one that runs");
  check(!w.rows[1].waits && !w.rows[1].over && w.rows[1].passed == 65 * crui::pct, "its bar");
  check(w.says(2, "12:00 Lunch", "in 1 h 51 min") && w.rows[2].waits, "the next one");
  check(w.says(3, "13:30 Dentist", "High Street"), "a later one says where");
  check(w.says(4, "15:00 Review", "1 h 30 min"), "or how long");

  check(at(thursday + 11h, a_day).how.now == 2, "between two, the next one matters");
  check(at(thursday + 11h, a_day).says(2, "12:00 Lunch", "in 1 h"), "a whole hour");
  const written evening = at(thursday + 20h, a_day);
  check(evening.how.now == 4 && evening.rows[4].over, "after the last, the last one matters");
}

void the_edges_of_an_entry() {
  check(
    at(thursday + 9h + 29min + 59s, a_day).says(1, "09:30 Stand-up", "in 1 min, room 1"),
    "a second before"
  );
  check(
    at(thursday + 9h + 30min, a_day).says(1, "09:30 Stand-up", "1 h left, room 1"), "it begins"
  );
  check(
    at(thursday + 10h + 29min + 59s, a_day).says(1, "09:30 Stand-up", "1 min left, room 1"),
    "the last second"
  );
  check(at(thursday + 10h + 30min, a_day).rows[1].over, "its end is no more a part of it");
  const written point = at(thursday + 8h, {of(thursday + 9h, thursday + 9h, "Call")});
  check(point.says(0, "09:00 Call", "in 1 h"), "one with no length");
  check(
    at(thursday + 9h, {of(thursday + 9h, thursday + 9h, "Call")}).says(0, "09:00 Call", ""),
    "is over at once"
  );
  const written midnight =
    at(thursday + 8h, {of(local_seconds{thursday}, local_seconds{thursday}, "Call")});
  check(midnight.how.count == 1, "one at midnight is on this day");
}

void the_days_beside() {
  const written tomorrow = at(thursday - 14h, a_day);
  check(
    tomorrow.how.now == 0 && tomorrow.says(2, "12:00 Lunch", "45 min"),
    "another day counts no minutes"
  );
  const written night =
    at(thursday + 1h, {of(thursday - 2h, thursday + 7h + 15min, "Night train", "platform 4")});
  check(night.says(0, "TO 07:15 Night train", "6 h 15 min left, platform 4"), "one from yesterday");
  check(
    at(thursday, {of(thursday - 2h, local_seconds{thursday}, "Film")}).how.count == 0,
    "it ended at midnight"
  );
  const written trip = at(thursday + 1h, {of(thursday - 2h, thursday + days{2}, "Trip")});
  check(trip.says(0, "Trip", "47 h left"), "one over the whole day");
}

void whole_days() {
  appointment holiday = of(thursday, thursday + days{1}, "Holiday", "Coast");
  holiday.whole_days  = true;
  std::vector<appointment> all{holiday};
  all.insert(all.end(), a_day.begin(), a_day.end());
  const written w = at(thursday + 8h + 30min, all);
  check(
    w.says(0, "Holiday", "all day, Coast") && !w.rows[0].over && w.rows[0].waits, "it has no bar"
  );
  check(w.how.now == 2, "and does not hide what comes next");
  check(at(thursday + days{1}, all).rows[0].over, "it is over at midnight");
}

void what_does_not_fit_is_said() {
  std::vector<appointment> many(20, of(thursday + 9h, thursday + 10h, "Call"));
  const written w = at(thursday + 8h, many);
  check(
    w.how.count == watch::rows_a_day && w.says(15, "5 MORE", "not shown on the watch"), "too many"
  );
  many.resize(16);
  check(at(thursday + 8h, many).says(15, "09:00 Call", "1 h"), "as many as there are rows");
  check(
    at(thursday + 8h, many, thursday, 3).says(15, "4 MORE", "not shown on the watch"),
    "and some not read"
  );
  check(
    at(thursday + 8h, a_day, thursday, 2).says(5, "2 MORE", "not shown on the watch"),
    "some not read"
  );
  check(at(thursday - 14h, a_day, thursday, 2).how.count == 5, "which today alone says");
  check(at(thursday + 8h, {}).how.count == 0, "an empty day");
  const written longest = at(
    thursday + 1h,
    {of(
      thursday - 2h,
      thursday + 23h + 59min,
      std::string(63, 'W').c_str(),
      std::string(63, 'M').c_str()
    )}
  );
  check(
    std::strlen(longest.rows[0].title) == 63 + 9 &&
      std::string_view{longest.rows[0].note}.ends_with("MM"),
    "the longest texts"
  );
}

}  // namespace

int main() {
  a_day_as_it_passes();
  the_edges_of_an_entry();
  the_days_beside();
  whole_days();
  what_does_not_fit_is_said();
  std::puts("the agenda's rows say what they should");
}
