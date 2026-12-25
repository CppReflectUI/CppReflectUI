// The agenda of a real calendar: what a row says changes with the clock, days differ in length, and a
// watch with nothing to show says why. The scenario is the platform: it tells the entries and the time.

#include "scenarios.hpp"

#include "../calendar.hpp"
#include "../screens/pages.hpp"
#include "../state.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <string_view>

namespace watch::scenarios {

namespace {

using namespace std::chrono_literals;
using std::chrono::days;

constexpr std::chrono::local_days monday{std::chrono::year{2026} / 3 / 2};
constexpr int today = 1;

constexpr appointment entry_of(
  std::chrono::local_seconds from, std::chrono::minutes lasts, std::string_view title
) {
  appointment a{.from = from, .to = from + lasts};
  std::ranges::copy(title, a.title);
  return a;
}

constexpr std::array a_calendar{
  entry_of(monday + 9h, 30min, "Stand-up"),
  entry_of(monday + 11h, 1h, "Planning"),
  entry_of(monday + 15h, 1h, "Review with everyone who works on the second floor"),
  entry_of(monday + days{1} + 8h, 1h, "Train"),
};

crui::task<> open_the_agenda(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  nav.go(screen::agenda);
  co_await crui::sleep(settled);
}

crui::task<> a_day_that_passes(crui::scenario& s, stage on) {
  set_calendar(calendar_is::read, a_calendar);
  set_wall_time(monday + 9h + 10min);
  s.step("Open the agenda at ten past nine");
  co_await open_the_agenda(s, on);
  s.expect("It is Monday", shows(on, "MON 2 MAR"));
  s.expect("The stand-up runs, at the centre", agenda_entry() == 0 && shows(on, "20 min left"));
  s.expect("The next entry says when it begins", shows(on, "in 1 h 50 min"));
  s.step("Wait a minute");
  set_wall_time(monday + 9h + 11min);
  co_await crui::sleep(settled);
  s.expect("A minute less is left", shows(on, "19 min left") && shows(on, "in 1 h 49 min"));
  s.step("Wait until it is over");
  set_wall_time(monday + 9h + 30min);
  co_await crui::sleep(settled);
  s.expect("It says how long it took", shows(on, "09:00 Stand-up") && shows(on, "30 min"));
  s.expect("The list stays where the wearer has it", agenda_entry() == 0);
  s.step("Go back and open the agenda again");
  co_await pull_up(on);
  co_await open_the_agenda(s, on);
  s.expect("The next entry stands at the centre", agenda_entry() == 1);
  s.done();
}

crui::task<> days_of_other_lengths(crui::scenario& s, stage on) {
  set_calendar(calendar_is::read, a_calendar);
  set_wall_time(monday + 14h);
  s.step("Open the agenda at two");
  co_await open_the_agenda(s, on);
  s.expect("The third entry stands at the centre", agenda_entry() == 2);
  s.step("Swipe to tomorrow");
  co_await swipe(on, -1);
  s.expect("Its one entry is at the centre", shows(on, "08:00 Train") && agenda_entry() == 0);
  s.step("Turn the bezel three steps");
  const picture before = picture_of(on);
  co_await turn(on, 3);
  s.expect("Nothing lies further on", same(picture_of(on), before));
  s.step("Pull the list far up");
  co_await drag(on, {.from = centre, .down_by = -a_way_a_read, .pace = slow, .moves = 12});
  co_await crui::sleep(settled);
  s.expect("It comes back to its entry", same(picture_of(on), before));
  s.step("Swipe to yesterday");
  co_await swipe(on, 1);
  co_await swipe(on, 1);
  s.expect("Nothing is planned there", shows(on, "SUN 1 MAR") && shows(on, "NOTHING PLANNED"));
  s.done();
}

crui::task<> midnight(crui::scenario& s, stage on) {
  set_calendar(calendar_is::read, a_calendar);
  set_wall_time(monday + 23h + 59min);
  s.step("Open the agenda a minute before midnight");
  co_await open_the_agenda(s, on);
  s.expect("It is Monday", shows(on, "MON 2 MAR") && agenda_day() == today);
  s.step("Wait for midnight");
  set_wall_time(monday + days{1});
  co_await crui::sleep(settled);
  s.expect("Today is Tuesday", shows(on, "TUE 3 MAR") && agenda_day() == today);
  s.expect("Its entry is there", shows(on, "08:00 Train") && shows(on, "in 8 h"));
  s.done();
}

crui::task<> nothing_to_show(crui::scenario& s, stage on) {
  set_calendar(calendar_is::missing);
  s.step("Open the agenda of a watch that was told of no calendar");
  co_await open_the_agenda(s, on);
  s.expect("It says so", shows(on, "NO CALENDAR"));
  s.step("Tell it of one that was not read yet");
  set_calendar(calendar_is::awaited);
  co_await crui::sleep(settled);
  s.expect("It says so", shows(on, "NOT READ YET"));
  s.step("Let its link give a page that is none");
  set_calendar(calendar_is::no_calendar_there);
  co_await crui::sleep(settled);
  s.expect("It says so", shows(on, "NOT A CALENDAR"));
  s.step("Read a calendar with one entry, and five the watch cannot show");
  set_calendar(calendar_is::read, std::span{a_calendar}.first(1), 5);
  set_wall_time(monday + 8h);
  co_await crui::sleep(settled);
  s.expect("The entry is there", shows(on, "09:00 Stand-up"));
  s.expect("So is how many are missing", shows(on, "5 MORE") && !shows(on, "NOT READ YET"));
  s.done();
}

// Text from outside the watch: the letters of the wearer's language, in every font that draws them.
crui::task<> polish_letters(crui::scenario& s, stage on) {
  appointment boat = entry_of(monday + 14h + 30min, 1h, "Zażółć gęślą jaźń: ŻÓŁTA ŁÓDŹ");
  std::ranges::copy(std::string_view{"Przystań Śródka 3, Ćmielów"}, boat.place);
  set_calendar(calendar_is::read, std::span{&boat, 1});
  set_wall_time(monday + 14h + 40min);
  s.step("Open the agenda of a calendar in Polish");
  co_await open_the_agenda(s, on);
  s.expect(
    "The title is there, with its letters", shows(on, "14:30 Zażółć gęślą jaźń: ŻÓŁTA ŁÓDŹ")
  );
  s.expect("So is the place", shows(on, "50 min left, Przystań Śródka 3, Ćmielów"));
  s.done();
}

// How far below the middle of the face the wearer sees the time, and whether it stands in the strip at
// the right edge, beside the entries.
constexpr char the_time[] = "10:00";
int time_below_the_middle(stage on) {
  const crui::area where =
    crui::track<2>{crui::widget_with_text(on.display, the_time)}.first().where;
  return where.y + where.height / 2 - across / 2;
}
bool time_is_beside_the_entries(stage on) {
  const crui::area where =
    crui::track<2>{crui::widget_with_text(on.display, the_time)}.first().where;
  return where.x >= across - tok.layout.side->raw();
}

// The time of day shows where now stands among the entries, and brings the wearer back to it.
crui::task<> the_time_marks_now(crui::scenario& s, stage on) {
  constexpr int a_row      = tok.layout.pitch->raw();
  constexpr int half_a_row = a_row / 2;
  set_calendar(calendar_is::read, a_calendar);
  set_wall_time(monday + 9h + 10min);
  clock = the_time;
  s.step("Open the agenda while the stand-up runs");
  co_await open_the_agenda(s, on);
  s.expect("The time stands at the right edge", time_is_beside_the_entries(on));
  s.expect("It stands beside the entry that runs", time_below_the_middle(on) == 0);
  s.step("Wait until the stand-up is over");
  set_wall_time(monday + 10h);
  co_await crui::sleep(settled);
  s.expect("It stands at the gap before the next entry", time_below_the_middle(on) == half_a_row);
  s.step("Turn the bezel one step");
  co_await turn(on, 1);
  co_await crui::sleep(settled);  // the list is still coming to rest
  s.expect("It follows the gap up", time_below_the_middle(on) == half_a_row - a_row);
  s.step("Turn the bezel two steps on");
  co_await turn(on, 2);
  s.expect("Now is out of view: the time waits at the middle", time_below_the_middle(on) == 0);
  s.step("Tap the time");
  co_await tap_on(s, on, the_time);
  co_await crui::sleep(settled);
  s.expect("The next entry is at the centre", agenda_entry() == 1);
  s.expect("The time is at its gap again", time_below_the_middle(on) == -half_a_row);
  s.step("Swipe to tomorrow, and tap the time");
  co_await swipe(on, -1);
  co_await tap_on(s, on, the_time);
  co_await crui::sleep(settled);
  s.expect("Tomorrow has no now: the time waits at the middle", time_below_the_middle(on) == 0);
  s.expect("The tap moved nothing", agenda_entry() == 0 && shows(on, "08:00 Train"));
  s.done();
}

constexpr entry all[]{
  {"agenda_passes", "The agenda follows the clock", &a_day_that_passes},
  {"agenda_lengths", "Days with many entries, one and none", &days_of_other_lengths},
  {"agenda_midnight", "The agenda at midnight", &midnight},
  {"agenda_empty", "An agenda with nothing to show says why", &nothing_to_show},
  {"agenda_polish", "A calendar in Polish shows its letters", &polish_letters},
  {"agenda_now", "The time shows where now stands in the agenda", &the_time_marks_now},
};

}  // namespace

std::span<const entry> agenda_scenarios() { return all; }

}  // namespace watch::scenarios
