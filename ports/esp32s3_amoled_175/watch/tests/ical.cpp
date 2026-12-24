// The calendar reader on the desk. The files are made up here, in the forms that Google, Apple and Outlook write.
#include "ical.hpp"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace std::string_view_literals;
using namespace std::chrono_literals;
using namespace std::chrono;

int failures = 0;
#define CHECK(...) \
  if (!(__VA_ARGS__)) { \
    std::printf("%s:%d: %s\n", __FILE__, __LINE__, #__VA_ARGS__); \
    ++failures; \
  }

struct came {
  ical::result how;
  std::vector<ical::entry> entries;
};

constexpr local_days thursday{2026y / December / 10};
constexpr seconds warsaw = 1h;

came read(std::string_view file, ical::asked_days which, std::size_t piece = 4096, std::size_t room = 64) {
  came out{.how = {}, .entries = std::vector<ical::entry>(room)};
  const auto reader = std::make_unique<ical::reader>(which, out.entries);
  for (std::size_t at = 0; at < file.size(); at += piece) reader->take(file.substr(at, piece));
  out.how = reader->finish();
  out.entries.resize(out.how.entries);
  return out;
}

std::string calendar(std::string_view events) {
  return "BEGIN:VCALENDAR\r\nVERSION:2.0\r\n"
         "BEGIN:VTIMEZONE\r\nTZID:Europe/Warsaw\r\n"
         "BEGIN:DAYLIGHT\r\nTZOFFSETFROM:+0100\r\nTZOFFSETTO:+0200\r\nDTSTART:19700329T020000\r\n"
         "RRULE:FREQ=YEARLY;BYMONTH=3;BYDAY=-1SU\r\nEND:DAYLIGHT\r\n"
         "BEGIN:STANDARD\r\nTZOFFSETFROM:+0200\r\nTZOFFSETTO:+0100\r\nDTSTART:19701025T030000\r\n"
         "RRULE:FREQ=YEARLY;BYMONTH=10;BYDAY=-1SU\r\nEND:STANDARD\r\nEND:VTIMEZONE\r\n"
         "BEGIN:VTIMEZONE\r\nTZID:America/New_York\r\n"
         "BEGIN:DAYLIGHT\r\nTZOFFSETFROM:-0500\r\nTZOFFSETTO:-0400\r\nDTSTART:20070311T020000\r\n"
         "RRULE:FREQ=YEARLY;BYMONTH=3;BYDAY=2SU\r\nEND:DAYLIGHT\r\n"
         "BEGIN:STANDARD\r\nTZOFFSETFROM:-0400\r\nTZOFFSETTO:-0500\r\nDTSTART:20071104T020000\r\n"
         "RRULE:FREQ=YEARLY;BYMONTH=11;BYDAY=1SU\r\nEND:STANDARD\r\nEND:VTIMEZONE\r\n" +
         std::string{events} + "END:VCALENDAR\r\n";
}

std::string event(std::string_view lines) { return "BEGIN:VEVENT\r\n" + std::string{lines} + "END:VEVENT\r\n"; }

came on_thursday(std::string_view lines) {
  return read(calendar(event(lines)), {.first = thursday, .count = 1, .ahead = warsaw});
}

bool is(const ical::text& t, std::string_view s) { return s == t.data(); }

void one_entry_is_read_wherever_the_file_is_cut() {
  const std::string file = calendar(event("UID:1\r\nDTSTART;TZID=Europe/Warsaw:20261210T093000\r\n"
                                          "DTEND;TZID=Europe/Warsaw:20261210T100000\r\n"
                                          "SUMMARY:Stand-up\\, with a very\r\n  long name\r\nLOCATION:Room 1\\nFloor 2\r\n"));
  for (const std::size_t piece : {1UZ, 2UZ, 3UZ, 7UZ, 64UZ, 4096UZ}) {
    const came c = read(file, {.first = thursday, .count = 1, .ahead = warsaw}, piece);
    CHECK(c.how.entries == 1 && c.how.complete && c.how.not_read == 0 && c.how.left_out == 0);
    CHECK(!c.entries.empty() && c.entries[0].from == thursday + 9h + 30min && c.entries[0].to == thursday + 10h);
    CHECK(!c.entries.empty() && is(c.entries[0].title, "Stand-up, with a very long name"));
    CHECK(!c.entries.empty() && is(c.entries[0].place, "Room 1 Floor 2") && !c.entries[0].whole_days);
  }
  // A file that breaks off says so, and gives what it held.
  const came cut = read(std::string_view{file}.substr(0, file.size() - 20), {.first = thursday, .count = 1, .ahead = warsaw});
  CHECK(!cut.how.complete);
}

void times_are_moved_to_the_wearers_wall() {
  const auto starts = [](std::string_view line) {
    const came c = on_thursday("UID:1\r\n" + std::string{line} + "\r\nDURATION:PT30M\r\nSUMMARY:A\r\n");
    return c.entries.empty() ? local_seconds{} : c.entries[0].from;
  };
  CHECK(starts("DTSTART:20261210T080000Z") == thursday + 9h);
  CHECK(starts("DTSTART:20261210T080000") == thursday + 8h);
  CHECK(starts("DTSTART;TZID=America/New_York:20261210T080000") == thursday + 14h);
  CHECK(starts("DTSTART;TZID=\"America/New_York\":20261210T080000") == thursday + 14h);
  CHECK(starts("DTSTART;TZID=Mars:20261210T080000") == thursday + 8h);  // a zone the file does not explain
  CHECK(starts("DTSTART:20261209T233000Z") == thursday + 30min);       // yesterday there, today here
  CHECK(starts("DTSTART:20261210T233000Z") == local_seconds{});        // tomorrow here
  // In summer both zones are an hour further, but not on the same day of March.
  const std::string call = event("UID:1\r\nDTSTART;TZID=America/New_York:20260105T080000\r\nRRULE:FREQ=DAILY\r\n"
                                 "DURATION:PT30M\r\nSUMMARY:A\r\n");
  const auto in_warsaw = [&](local_days day, seconds ahead) {
    const came c = read(calendar(call), {.first = day, .count = 1, .ahead = ahead});
    return c.entries.size() == 1 ? c.entries[0].from - day : seconds{-1};
  };
  CHECK(in_warsaw(local_days{2026y / March / 5}, 1h) == 14h);
  CHECK(in_warsaw(local_days{2026y / March / 20}, 1h) == 13h);  // New York has changed, Warsaw has not
  CHECK(in_warsaw(local_days{2026y / July / 1}, 2h) == 14h);
  CHECK(in_warsaw(local_days{2026y / October / 27}, 1h) == 13h);
  CHECK(in_warsaw(local_days{2026y / November / 20}, 1h) == 14h);
}

// The night the clocks change lies between now and an entry of tomorrow: it stands where the wall will be then.
void the_wearers_own_clock_changes() {
  const auto tomorrow = [](local_days today, seconds ahead, std::string_view starts) {
    const came c = read(calendar(event("UID:1\r\nDTSTART" + std::string{starts} + "\r\nDURATION:PT30M\r\n")),
                        {.first = today, .count = 2, .ahead = ahead, .now = today + 20h});
    return c.entries.size() == 1 ? c.entries[0].from - (today + days{1}) : seconds{-1};
  };
  constexpr local_days in_spring{2026y / March / 28}, in_autumn{2026y / October / 24};
  CHECK(tomorrow(in_spring, 1h, ";TZID=Europe/Warsaw:20260329T100000") == 10h);
  CHECK(tomorrow(in_spring, 1h, ":20260329T080000Z") == 10h);
  CHECK(tomorrow(in_spring, 1h, ":20260329T003000Z") == 1h + 30min);  // before the change at 01:00 universal
  CHECK(tomorrow(in_spring, 1h, ":20260329T010000Z") == 3h);
  CHECK(tomorrow(in_autumn, 2h, ";TZID=Europe/Warsaw:20261025T100000") == 10h);
  CHECK(tomorrow(in_autumn, 2h, ":20261025T090000Z") == 10h);
  CHECK(tomorrow(in_autumn, 2h, ";TZID=America/New_York:20261025T050000") == 10h);
}

void whole_days_and_lengths() {
  const came one = on_thursday("UID:1\r\nDTSTART;VALUE=DATE:20261210\r\nSUMMARY:Holiday\r\n");
  CHECK(one.entries.size() == 1 && one.entries[0].whole_days && one.entries[0].to == thursday + days{1});
  CHECK(on_thursday("UID:1\r\nDTSTART;VALUE=DATE:20261207\r\nDTEND;VALUE=DATE:20261212\r\n").entries.size() == 1);
  // The end of a whole day is the day after: one that ends today was yesterday's.
  CHECK(on_thursday("UID:1\r\nDTSTART;VALUE=DATE:20261209\r\nDTEND;VALUE=DATE:20261210\r\n").entries.empty());
  const came night = on_thursday("UID:1\r\nDTSTART:20261209T220000\r\nDURATION:P0DT9H15M\r\n");
  CHECK(night.entries.size() == 1 && night.entries[0].to == thursday + 7h + 15min);
  const came point = on_thursday("UID:1\r\nDTSTART:20261210T000000\r\n");
  CHECK(point.entries.size() == 1 && point.entries[0].to == point.entries[0].from);
  const came backwards = on_thursday("UID:1\r\nDTSTART:20261210T100000\r\nDTEND:20261210T090000\r\n");
  CHECK(backwards.entries.size() == 1 && backwards.entries[0].to == backwards.entries[0].from);
}

// An alarm has times and a text of its own, which are none of the entry's.
void an_alarm_changes_nothing() {
  const came c = on_thursday("UID:1\r\nDTSTART:20261210T100000\r\nDTEND:20261210T110000\r\nSUMMARY:Dentist\r\n"
                             "BEGIN:VALARM\r\nSUMMARY:Alarm\r\nDURATION:P9D\r\nTRIGGER:-PT15M\r\nEND:VALARM\r\n"
                             "LOCATION:High Street\r\n");
  CHECK(c.entries.size() == 1 && is(c.entries[0].title, "Dentist") && is(c.entries[0].place, "High Street"));
  CHECK(c.entries.size() == 1 && c.entries[0].to == thursday + 11h);
}

bool falls(std::string_view start, std::string_view rule, local_days day) {
  const came c = read(calendar(event("UID:1\r\nDTSTART:" + std::string{start} + "T100000\r\nRRULE:" + std::string{rule} +
                                     "\r\nSUMMARY:A\r\n")),
                      {.first = day, .count = 1, .ahead = warsaw});
  CHECK(c.how.not_read == 0);
  return c.entries.size() == 1;
}

void rules() {
  const local_days next_week = thursday + days{7};
  CHECK(falls("20261203", "FREQ=WEEKLY", thursday) && !falls("20261203", "FREQ=WEEKLY", thursday + days{1}));
  CHECK(!falls("20261203", "FREQ=WEEKLY;INTERVAL=2", thursday) && falls("20261203", "FREQ=WEEKLY;INTERVAL=2", next_week));
  CHECK(falls("20261130", "FREQ=WEEKLY;BYDAY=MO,TH", thursday) && !falls("20261130", "FREQ=WEEKLY;BYDAY=MO,WE", thursday));
  CHECK(falls("20261210", "FREQ=WEEKLY;BYDAY=MO", thursday));  // the first is always one
  CHECK(falls("20260110", "FREQ=MONTHLY", thursday) && falls("20260108", "FREQ=MONTHLY;BYDAY=2TH", thursday));
  CHECK(!falls("20260108", "FREQ=MONTHLY;BYDAY=3TH", thursday) && falls("20260108", "FREQ=MONTHLY;BYDAY=-4TH", thursday));
  CHECK(falls("20260101", "FREQ=MONTHLY;BYMONTHDAY=-22", thursday) && falls("20251210", "FREQ=YEARLY", thursday));
  CHECK(falls("20260101", "FREQ=MONTHLY;BYDAY=MO,TU,WE,TH,FR;BYSETPOS=8", thursday));
  CHECK(falls("20260101", "FREQ=MONTHLY;BYDAY=MO,TU,WE,TH,FR;BYSETPOS=-16", thursday));
  CHECK(falls("20101209", "FREQ=YEARLY;BYMONTH=12;BYDAY=2TH", thursday) && !falls("20251110", "FREQ=YEARLY", thursday));
  // The end of a rule: by its last day, and by a count that began long ago.
  CHECK(falls("20261203", "FREQ=WEEKLY;UNTIL=20261210", thursday) && !falls("20261203", "FREQ=WEEKLY;UNTIL=20261209", thursday));
  CHECK(falls("20261203", "FREQ=WEEKLY;UNTIL=20261210T090000Z", thursday));
  CHECK(!falls("20261203", "FREQ=WEEKLY;UNTIL=20261210T085959Z", thursday));
  CHECK(falls("20260101", "FREQ=WEEKLY;COUNT=50", thursday) && !falls("20260101", "FREQ=WEEKLY;COUNT=49", thursday));
  CHECK(!falls("20261211", "FREQ=DAILY", thursday));
}

void an_entry_taken_out_or_moved() {
  const std::string daily = "UID:1\r\nDTSTART;TZID=Europe/Warsaw:20261201T100000\r\nRRULE:FREQ=DAILY\r\nSUMMARY:Daily\r\n";
  CHECK(on_thursday(daily + "EXDATE;TZID=Europe/Warsaw:20261209T100000,20261210T100000\r\n").entries.empty());
  CHECK(on_thursday(daily + "EXDATE:20261210T090000Z\r\n").entries.empty());
  CHECK(on_thursday(daily + "EXDATE;TZID=Europe/Warsaw:20261211T100000\r\n").entries.size() == 1);
  const std::string moved = event("UID:1\r\nRECURRENCE-ID;TZID=Europe/Warsaw:20261210T100000\r\n"
                                  "DTSTART;TZID=Europe/Warsaw:20261210T150000\r\nSUMMARY:Moved\r\n");
  const std::string gone = event("UID:1\r\nRECURRENCE-ID:20261210T090000Z\r\nDTSTART:20261210T090000Z\r\nSTATUS:CANCELLED\r\n");
  const ical::asked_days today{.first = thursday, .count = 1, .ahead = warsaw};
  // The change may stand before the entry it changes.
  for (const std::string& file : {event(daily) + moved, moved + event(daily)}) {
    const came c = read(calendar(file), today);
    CHECK(c.entries.size() == 1 && is(c.entries[0].title, "Moved") && c.entries[0].from == thursday + 15h);
  }
  CHECK(read(calendar(event(daily) + gone), today).entries.empty());
  const std::string another = event("UID:2\r\nRECURRENCE-ID:20261210T090000Z\r\nDTSTART:20261212T090000Z\r\n");
  CHECK(read(calendar(event(daily) + another), today).entries.size() == 1);
}

void what_is_not_understood_is_counted() {
  const auto not_read = [](std::string_view lines) {
    const came c = on_thursday("UID:1\r\n" + std::string{lines});
    CHECK(c.entries.empty());
    return c.how.not_read;
  };
  CHECK(not_read("DTSTART:20261201T100000\r\nRRULE:FREQ=HOURLY\r\n") == 1);
  CHECK(not_read("DTSTART:20261201T100000\r\nRRULE:FREQ=YEARLY;BYWEEKNO=50\r\n") == 1);
  CHECK(not_read("DTSTART:20261201T100000\r\nRDATE:20261210T100000\r\n") == 1);
  CHECK(not_read("DTSTART:2026-12-10\r\n") == 1 && not_read("DTSTART:20261310\r\n") == 1 && not_read("SUMMARY:A\r\n") == 1);
  CHECK(not_read("DTSTART:20261210T250000\r\n") == 1 && not_read("DTSTART:20261210T10000\r\n") == 1);
  // One that cannot lie on these days is no loss.
  CHECK(not_read("DTSTART:20270201T100000\r\nRRULE:FREQ=HOURLY\r\n") == 0);
}

void the_room_is_kept() {
  std::string many;
  for (int i = 0; i < 100; ++i) many += event("UID:1\r\nDTSTART:20261210T100000\r\n");
  const came c = read(calendar(many), {.first = thursday, .count = 1, .ahead = warsaw}, 4096, 10);
  CHECK(c.how.entries == 10 && c.how.left_out == 90);
  const came more = read(calendar(many), {.first = thursday, .count = 1, .ahead = warsaw}, 4096, 200);
  CHECK(more.how.entries == 64 && more.how.left_out == 36);
  // A text is cut at a whole character.
  std::string title(ical::text_bytes - 2, 'a');
  const came cut = on_thursday("UID:1\r\nDTSTART:20261210T100000\r\nSUMMARY:" + title + "\xc5\x82\r\n");
  CHECK(cut.entries.size() == 1 && is(cut.entries[0].title, title));
  const came whole = on_thursday("UID:1\r\nDTSTART:20261210T100000\r\nSUMMARY:" + title.substr(1) + "\xc5\x82\r\n");
  CHECK(whole.entries.size() == 1 && is(whole.entries[0].title, title.substr(1) + "\xc5\x82"));
  // A line of any length does no harm to the lines after it.
  const came lines = on_thursday("UID:1\r\nDESCRIPTION:" + std::string(100'000, 'x') + "\r\nDTSTART:20261210T100000\r\n");
  CHECK(lines.entries.size() == 1);
}

void entries_are_sorted() {
  const came c = read(calendar(event("UID:1\r\nDTSTART:20261211T080000\r\nSUMMARY:C\r\n") +
                               event("UID:2\r\nDTSTART:20261210T000000\r\nSUMMARY:B\r\n") +
                               event("UID:3\r\nDTSTART;VALUE=DATE:20261210\r\nSUMMARY:A\r\n")),
                      {.first = thursday, .count = 3, .ahead = warsaw});
  CHECK(c.entries.size() == 3 && is(c.entries[0].title, "A") && is(c.entries[1].title, "B") && is(c.entries[2].title, "C"));
}

// Ten years of a busy calendar are read whole: single entries, series that ended, series that go on, and some that
// ask for the last working day of a month.
void a_large_calendar_is_read_whole() {
  std::string years;
  const auto add = [&](int times, const std::string& rule) {
    for (int i = 0; i < times; ++i)
      years += event("UID:" + std::to_string(years.size()) + "\r\nDTSTART;TZID=Europe/Warsaw:" +
                     std::to_string(2017 + i % 10) + "0302T100000\r\nDURATION:PT1H\r\n" + rule);
  };
  add(4'000, "");
  add(400, "RRULE:FREQ=WEEKLY;COUNT=30\r\n");
  add(40, "RRULE:FREQ=DAILY;COUNT=5000\r\n");
  add(150, "RRULE:FREQ=WEEKLY;BYDAY=MO,WE\r\n");
  add(60, "RRULE:FREQ=MONTHLY;BYDAY=MO,TU,WE,TH,FR;BYSETPOS=-1\r\n");
  CHECK(read(calendar(years), {.first = thursday, .count = 4, .ahead = warsaw}).how.not_read == 0);
}

// How many entries of a file with `times` times `part` are left out as too much work.
std::size_t given_up_of(int times, const std::string& part) {
  std::string many;
  for (int i = 0; i < times; ++i) many += part;
  return read(calendar(many), {.first = thursday, .count = 1, .ahead = warsaw}).how.not_read;
}

// The work of a whole file has an end, whatever its rules are: one with a count is followed from its first day, a
// long entry from a year before, a position through each month, and a clock through a year for each of its changes.
void a_file_made_to_waste_time_ends() {
  const std::string counted = event("UID:1\r\nDTSTART:19300101T100000\r\nRRULE:FREQ=DAILY;COUNT=99999\r\n");
  const std::string lasting =
    event("UID:1\r\nDTSTART:20200101T100000\r\nDURATION:P366D\r\n"
          "RRULE:FREQ=MONTHLY;BYDAY=MO,TU,WE,TH,FR,SA,SU;BYSETPOS=31\r\n");
  const std::string ticking =
    "BEGIN:STANDARD\r\nDTSTART:19701025T030000\r\nTZOFFSETTO:+0100\r\nRRULE:FREQ=DAILY\r\nEND:STANDARD\r\n";
  CHECK(given_up_of(1, counted) == 0 && given_up_of(2'000, counted) > 0);
  CHECK(given_up_of(1, lasting) == 0 && given_up_of(2'000, lasting) > 0);
  CHECK(given_up_of(1, "BEGIN:VTIMEZONE\r\nTZID:A\r\n" + ticking + "END:VTIMEZONE\r\n") == 0);
  std::string clock = "BEGIN:VTIMEZONE\r\nTZID:A\r\n";
  for (int i = 0; i < 5'000; ++i) clock += ticking;
  CHECK(given_up_of(1, clock + "END:VTIMEZONE\r\n") > 0);
}

}  // namespace

// With arguments: the days of a file, for a comparison with another reader (tools of the desk only).
int main(int argc, char** argv) {
  if (argc == 5) {
    std::string file;
    for (int c = std::getchar(); c != EOF; c = std::getchar()) file += static_cast<char>(c);
    const local_days first{year{std::atoi(argv[1])} / std::atoi(argv[2]) / std::atoi(argv[3])};
    for (const auto& e : read(file, {.first = first, .count = std::atoi(argv[4]), .ahead = 0s}).entries)
      std::printf("%s %s\n", std::to_string(e.from.time_since_epoch().count()).c_str(), e.title.data());
    return 0;
  }
  one_entry_is_read_wherever_the_file_is_cut();
  times_are_moved_to_the_wearers_wall();
  the_wearers_own_clock_changes();
  whole_days_and_lengths();
  an_alarm_changes_nothing();
  rules();
  an_entry_taken_out_or_moved();
  what_is_not_understood_is_counted();
  the_room_is_kept();
  entries_are_sorted();
  a_large_calendar_is_read_whole();
  a_file_made_to_waste_time_ends();
  return failures == 0 ? 0 : 1;
}
