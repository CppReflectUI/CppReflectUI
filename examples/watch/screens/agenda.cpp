// The agenda: the entries of a day over the whole height of the face. The entry at the centre is
// the choice, and the edge of the face cuts the earlier and the later ones. The list stands at
// one place, a state, and the window keeps the widgets of the rows that fit and of no other. A
// turn or a finger moves the list, and a swipe to the side changes the day. The platform tells the
// entries and the time (calendar.hpp), and what a row says changes with the minute.

#include "carry.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../calendar.hpp"
#include "../state.hpp"

#include <crui/computed.hpp>
#include <crui/crui.hpp>
#include <crui/gesture.hpp>
#include <crui/icons.hpp>
#include <crui/list.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <optional>
#include <span>
#include <string_view>

namespace watch {
namespace {

using namespace crui::units;

//! [days]
// The day before today, today and the day after.
constexpr int today    = 1;
constexpr int last_day = 2;

// What the platform told. The watch says nothing about a day before it knows the time.
constinit calendar_is known = calendar_is::missing;
constinit std::array<appointment, most_appointments> told{};
constinit std::size_t told_count = 0;
constinit int left_out           = 0;
constinit std::optional<std::chrono::local_seconds> wall_time;

// The entries of the day that is shown, and which of them stands at the centre.
constinit crui::list<agenda_row, rows_a_day> entries;
constinit crui::state shown_day{crui::counter{today}};
constinit crui::state chosen{crui::counter{0}};
constinit crui::state<const char*> day_name{""};

int last() { return entries.empty() ? 0 : static_cast<int>(entries.size()) - 1; }
//! [days]

//! [empty]
// What the agenda says in place of entries.
struct words {
  const char* says;
  const char* hint;
};
constexpr words no_time{"NO TIME YET", ""};
constexpr words no_calendar{"NO CALENDAR", "Send its link from a computer."};
constexpr words not_read{"NOT READ YET", "The calendar comes over Wi-Fi."};
constexpr words not_there{"NOT A CALENDAR", "The link gave something else."};
constexpr words no_entries{"NOTHING PLANNED", ""};

constinit crui::state<const char*> empty_says{no_calendar.says};
constinit crui::state<const char*> empty_hint{no_calendar.hint};
constinit crui::computed has_entries{[](crui::counter n) { return n.value > 0; }, entries.count()};

const words& words_now() {
  if (known == calendar_is::missing) return no_calendar;
  if (known == calendar_is::awaited) return not_read;
  if (known == calendar_is::no_calendar_there) return not_there;
  return wall_time ? no_entries : no_time;
}
//! [empty]

//! [place]
constexpr int across = tok.size.face->raw();
constexpr int pitch  = tok.layout.pitch->raw();
constexpr int top    = tok.layout.entry_top->raw();
constexpr int side   = tok.layout.side->raw();

// The window keeps the rows that the face shows at once, and the two its edges cut.
constexpr int kept = across / pitch + 2;

// How far the list has moved when an entry stands at the centre: before the first entry the
// window is empty, so the place of the first is less than nothing.
constexpr int place_of(int at) { return at * pitch - top; }

// The place of the list, and where its window stands from the left: a change of the day moves
// the window off the face and brings it back from the other side.
constinit crui::state pan{place_of(0) * px};
constinit crui::state window_x{side * px};
//! [place]

//! [now]
// Where now stands in the day that is shown, counted in half rows from the middle of the first entry: an
// even number is the entry that runs, an odd one the gap before the entry that comes next.
constexpr int now_in_half_rows(std::span<const agenda_row> rows) {
  for (std::size_t i = 0; i < rows.size(); ++i) {
    if (rows[i].over) continue;
    return static_cast<int>(2 * i) - (rows[i].waits ? 1 : 0);
  }
  return static_cast<int>(2 * rows.size()) - 1;
}
constexpr int place_of_half_row(int half_rows) { return half_rows * pitch / 2 - top; }
// The entry that a tap on the time brings to the centre: the one that runs, or the next.
constexpr int entry_of_half_row(int half_rows) { return (half_rows + 1) / 2; }

// The place of now in the list, whether the day that is shown has one, and whether an entry runs.
constinit crui::state now_place{place_of_half_row(0) * px};
constinit crui::state now_marked{false};
constinit int now_entry = 0;

// The time stands at the right edge at the height of now while that is near the middle: further up or
// down the round edge would cut it, so there it waits at the middle with a mark of the way to now.
constexpr int reach = tok.layout.now_reach->raw();
constexpr bool near(crui::length from_middle) {
  return from_middle.raw() >= -reach && from_middle.raw() <= reach;
}
constinit crui::computed now_from_middle{
  [](crui::length now, crui::length list) { return (now.raw() - list.raw()) * px; }, now_place, pan
};
constinit crui::computed now_seen{
  [](bool marked, crui::length from_middle) { return marked && near(from_middle); },
  now_marked,
  now_from_middle
};
constinit crui::computed now_unseen{std::logical_not<>{}, now_seen};
constinit crui::computed time_from_middle{
  [](bool seen, crui::length from_middle) { return seen ? from_middle : 0 * px; },
  now_seen,
  now_from_middle
};
constinit crui::computed now_is_above{
  [](bool marked, crui::length from_middle) { return marked && from_middle.raw() < -reach; },
  now_marked,
  now_from_middle
};
constinit crui::computed now_is_below{
  [](bool marked, crui::length from_middle) { return marked && from_middle.raw() > reach; },
  now_marked,
  now_from_middle
};
constinit crui::computed now_not_above{std::logical_not<>{}, now_is_above};
constinit crui::computed now_not_below{std::logical_not<>{}, now_is_below};
// A line across the entries only where now lies between two of them: an entry that runs has its bar.
constinit crui::state now_in_a_gap{false};
constinit crui::computed no_line{
  [](bool seen, bool in_a_gap) { return !(seen && in_a_gap); }, now_seen, now_in_a_gap
};

void mark_now(std::span<const agenda_row> rows, bool is_today) {
  const int at = now_in_half_rows(rows);
  now_marked   = is_today && !rows.empty();
  now_in_a_gap = at % 2 != 0;
  now_place    = place_of_half_row(at) * px;
  now_entry    = entry_of_half_row(at);
}
//! [now]

//! [move]
void mark(int at, bool is_chosen) {
  if (static_cast<std::size_t>(at) >= entries.size()) return;  // a day with no entry has no choice
  entries.update(static_cast<std::size_t>(at), [&](agenda_row& e) { e.chosen = is_chosen; });
}

// The list comes to rest with the choice at the centre. A newer move takes over from where the
// list stands. The task belongs to the whole program: it ends when the list is there.
crui::task<> rest(int at) {
  co_await crui::animate(pan, place_of(at) * px, *tok.duration.settle, *tok.ease.out);
}

// The list rests on the choice again also when the choice stays: a finger may have moved it.
void choose(int at) {
  const int to = std::clamp<int>(at, 0, last());
  if (to != chosen.get().value) {
    mark(chosen.get().value, false);
    chosen = crui::counter{to};
    mark(to, true);
  }
  crui::spawn(rest(to));
}

// A step of the bezel is the next entry.
void turned(crui::counter steps) { choose(chosen.get().value + steps.value); }

// The place nearest to the centre when the list stands at `place`, in a day with every row it may have.
constexpr int furthest = static_cast<int>(rows_a_day) - 1;
constexpr int nearest(std::int64_t place) {
  return static_cast<int>(std::clamp<std::int64_t>((place + top + pitch / 2) / pitch, 0, furthest));
}

// A finger on the window moves the list freely, also past its last entry. When it leaves, the list comes to
// rest on the entry nearest to where its speed would carry it. The task belongs to the window: it ends with
// the page.
crui::task<> follow_the_finger(crui::obj window) {
  for (;;) {
    const crui::drag_speed left_at = co_await crui::dragged(
      window, {.y = crui::against_finger(pan, place_of(0) * px, place_of(furthest) * px)}
    );
    choose(nearest(std::int64_t{pan.get().raw()} + carried(left_at.y)));
  }
}
//! [move]

//! [day]
std::chrono::local_days day_at(int which) {
  return std::chrono::floor<std::chrono::days>(*wall_time) + std::chrono::days{which - today};
}

// THU 10 DEC
void name_the_day(std::chrono::local_days day) {
  static constexpr const char* weekdays[]{"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  static constexpr const char* months[]{
    "JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"
  };
  static constinit char name[sizeof "THU 10 DEC"]{};
  const std::chrono::year_month_day date{day};
  std::snprintf(
    name,
    sizeof name,
    "%s %u %s",
    weekdays[std::chrono::weekday{day}.c_encoding()],
    static_cast<unsigned>(date.day()) % 100,
    months[static_cast<unsigned>(date.month()) - 1]
  );
  day_name = name;
}

// Writes the day's rows as they stand now, and gives the row that matters now.
int show(int which) {
  static constinit std::array<agenda_row, rows_a_day> rows{};
  shown_day = crui::counter{which};
  entries.clear();
  agenda_rows written;
  if (wall_time) {
    name_the_day(day_at(which));
    if (known == calendar_is::read)
      written = write_the_rows(
        day_at(which), *wall_time, std::span{told}.first(told_count), left_out, rows
      );
  }
  for (const agenda_row& row : std::span{rows}.first(written.count))
    static_cast<void>(entries.push_back(row));  // the list has room for a day
  mark_now(std::span{rows}.first(written.count), which == today && wall_time.has_value());
  empty_says = words_now().says;
  empty_hint = words_now().hint;
  chosen     = crui::counter{std::min<int>(chosen.get().value, last())};
  mark(chosen.get().value, true);
  return static_cast<int>(written.now);
}

// The entries or the minute changed: the list stays where the wearer has it.
void show_again() {
  const int before = chosen.get().value;
  show(shown_day.get().value);
  if (chosen.get().value != before) crui::spawn(rest(chosen.get().value));
}

// Today opens with what runs, or what comes next, at the centre.
void open_at_what_matters() {
  const int at = show(shown_day.get().value);
  if (shown_day.get().value != today) return;
  mark(chosen.get().value, false);
  chosen = crui::counter{at};
  mark(at, true);
  pan = place_of(at) * px;
}

// The strip of the time is narrower than a finger: a press counts this far beside it.
constexpr int beside_the_time = (tok.size.target->raw() - side + 1) / 2;

// A tap on the time brings now back to the centre. On another day now is not there to go to.
void back_to_now() {
  if (now_marked.get()) choose(now_entry);
}

// The day changes in two halves: the list leaves to one side, then the other day comes in from
// the other. A later day comes from the right. The entry at the centre keeps its place in the
// day. The task belongs to the whole program and moves only states and the list, which live as
// long as the program: a wearer who leaves the agenda half-way finds the new day when they come
// back. With the page as its owner it would end there, with the window off the face.
constinit bool day_changes = false;
crui::task<> change_day(int to, int way) {
  co_await crui::animate(window_x, (side - way * across) * px, *tok.duration.day, *tok.ease.out);
  show(to);
  pan      = place_of(chosen.get().value) * px;  // the other day may have fewer entries
  window_x = (side + way * across) * px;
  co_await crui::animate(window_x, side * px, *tok.duration.day, *tok.ease.out);
  day_changes = false;
}

// A swipe to the left is the next day, one to the right the day before.
void swiped_aside(crui::swipe way) {
  const int by = way == crui::swipe::left ? 1 : way == crui::swipe::right ? -1 : 0;
  const int to = shown_day.get().value + by;
  if (by == 0 || to < 0 || to > last_day || day_changes) return;
  // Marked here and not in the task: no second change starts before the first runs. A task that
  // could not start changes nothing.
  day_changes = crui::spawn(change_day(to, by));
}
//! [day]

// The time and its carets lie on the face beside the entries, never on one.
constexpr auto on_ground = crui::text_ground(sig.color.ground);

//! [row]
// The row of an entry. An entry that is over is an outline, the one that runs has a bar along
// its foot, and the one at the centre a border and bright text.
constexpr auto entry_row = crui::group(
  {
    .checked      = crui::bind(&agenda_row::over),
    .clickable    = false,
    .scrollable   = false,
    .state_user_1 = crui::bind(&agenda_row::chosen),
    .style        = crui::look<"entry">,
  },
  crui::label({
    .long_mode = "dots",
    .text      = crui::bind(&agenda_row::title),
    .width     = 100 * pct,
    .style     = crui::look<"entry-text"> | label_text,
  }),
  crui::label({
    .long_mode = "dots",
    .text      = crui::bind(&agenda_row::note),
    .width     = 100 * pct,
    .style     = crui::look<"entry-text"> | caption_text,
  }),
  crui::group(
    {
      .clickable     = false,
      .hidden        = crui::bind(&agenda_row::waits),
      .ignore_layout = true,
      .scrollable    = false,
      .style         = crui::look<"entry-passed">,
    },
    crui::group({
      .clickable  = false,
      .scrollable = false,
      .width      = crui::bind(&agenda_row::passed),
      .style      = crui::look<"entry-passed-fill">,
    })
  )
);
//! [row]

constexpr auto empty_day = crui::group(
  {
    .clickable = false,
    .hidden    = crui::bind(has_entries),
    .style     = crui::look<"safe"> | crui::text_ground(sig.color.ground),
  },
  crui::label({.text = crui::bind(empty_says), .style = crui::look<"muted"> | label_text}),
  crui::label({.text = crui::bind(empty_hint), .style = crui::look<"muted"> | caption_text})
);

//! [agenda]
constexpr auto agenda = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"agenda">,
    .on_swiped  = &swiped_aside,
    .on_turned  = &turned,
  },
  crui::group(
    {
      .id         = "window",
      .scroll_dir = "none",
      .x          = crui::bind(window_x),
      .style      = crui::look<"agenda-window">,
    },
    crui::each_visible(
      entries, {.at = crui::bind(pan), .row_size = pitch * px, .rows = kept}, entry_row
    )
  ),
  empty_day,
  crui::group({
    .clickable  = false,
    .hidden     = crui::bind(no_line),
    .scrollable = false,
    .y          = crui::bind(now_from_middle),
    .style      = crui::look<"agenda-now-line">,
  }),
  crui::group(
    {
      .ext_click_area = beside_the_time,
      .scrollable     = false,
      .y              = crui::bind(time_from_middle),
      .style          = crui::look<"agenda-now">,
      .on_clicked     = &back_to_now,
    },
    crui::group({
      .clickable  = false,
      .hidden     = crui::bind(now_unseen),
      .scrollable = false,
      .style      = crui::look<"agenda-now-tick">,
    }),
    crui::icon<"caret-up">(
      {.align = "top_mid", .hidden = crui::bind(now_not_above), .style = mark_icons | on_ground}
    ),
    crui::label({.align = "center", .text = crui::bind(clock), .style = label_text | on_ground}),
    crui::icon<"caret-down">(
      {.align = "bottom_mid", .hidden = crui::bind(now_not_below), .style = mark_icons | on_ground}
    )
  ),
  crui::group(
    {.clickable = false, .scrollable = false, .style = crui::look<"agenda-side">},
    crui::label({
      .align = "center",
      .text  = crui::bind(day_name),
      .style = crui::look<"agenda-day"> | label_text |
               crui::contrast_unchecked<"the list passes under it only while the day changes"> |
               crui::style({.transform_rotation = crui::raw(-90 * deg)}),
    })
  )
);
//! [agenda]

}  // namespace

// The day's entries are there, and the finger is followed, from the moment the page is built.
void start(crui::held<agenda> page) {
  open_at_what_matters();
  const auto window = page->get<"window">();
  crui::spawn(follow_the_finger(window), window);
}

constinit const crui::page agenda_page = crui::page_of<agenda, {.on_shown = &start}>;

void set_calendar(calendar_is is, std::span<const appointment> all, int not_shown) {
  known      = is;
  told_count = std::min(all.size(), told.size());
  left_out   = not_shown + static_cast<int>(all.size() - told_count);
  std::ranges::copy(all.first(told_count), told.begin());
  show_again();
}

void set_wall_time(std::chrono::local_seconds told_now) {
  using std::chrono::minutes;
  if (wall_time && std::chrono::floor<minutes>(told_now) == std::chrono::floor<minutes>(*wall_time))
    return;
  wall_time = told_now;
  show_again();
}

int agenda_day() { return shown_day.get().value; }
int agenda_entry() { return chosen.get().value; }

}  // namespace watch
