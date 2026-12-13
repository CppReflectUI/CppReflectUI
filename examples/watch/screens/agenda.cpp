// The agenda: the entries of a day over the whole height of the face. The entry at the centre is
// the choice, and the edge of the face cuts the earlier and the later ones. The list stands at
// one place, a state, and the window keeps the widgets of the rows that fit and of no other. A
// turn or a finger moves the list, and a swipe to the side changes the day.

#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/gesture.hpp>
#include <crui/list.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace watch {
namespace {

using namespace crui::units;

//! [days]
// An entry as its row shows it. The time stands still at 10:09 of the second day, so what is
// over, what runs and how far it has passed are written here and not worked out.
struct entry {
  const char* title = "";
  const char* note  = "";
  bool over         = false;
  bool waits        = true;  // it does not run: its row shows no bar
  bool chosen       = false;
};

constexpr entry was(const char* title, const char* note) {
  return {.title = title, .note = note, .over = true};
}
constexpr entry runs(const char* title, const char* note) {
  return {.title = title, .note = note, .waits = false};
}
constexpr entry comes(const char* title, const char* note) {
  return {.title = title, .note = note};
}

constexpr std::size_t entries_a_day = 8;
struct day {
  const char* name;
  std::array<entry, entries_a_day> entries;
};

constexpr std::array days{
  day{
    "WED 9 DEC",
    {was("06:45 RUN", "5 km"),
     was("09:30 STAND-UP", "room 1"),
     was("11:00 PLANNING", "room 3"),
     was("12:30 LUNCH", "with Sam"),
     was("14:00 REVIEW", "room 2"),
     was("16:00 CALL JO", "30 min"),
     was("18:30 SHOPPING", "market"),
     was("20:00 DINNER", "at home")},
  },
  day{
    "THU 10 DEC",
    {was("07:00 SWIM", "done"),
     runs("09:30 STAND-UP", "21 min left"),
     comes("12:00 LUNCH", "in 1 h 51 min"),
     comes("13:30 DENTIST", "High Street"),
     comes("15:15 REVIEW", "room 2"),
     comes("16:30 CALL MIA", "20 min"),
     comes("18:00 RUN", "5 km"),
     comes("20:00 DINNER", "at home")},
  },
  day{
    "FRI 11 DEC",
    {comes("08:00 TRAIN", "platform 4"),
     comes("10:00 WORKSHOP", "all day"),
     comes("13:00 LUNCH", "with Sam"),
     comes("15:00 DEMO", "hall B"),
     comes("17:40 TRAIN", "platform 1"),
     comes("19:30 CINEMA", "screen 3"),
     comes("21:45 TAXI", "home"),
     comes("22:30 PACK", "for Saturday")},
  },
};
constexpr int today    = 1;
constexpr int last_day = static_cast<int>(days.size()) - 1;
constexpr int last     = static_cast<int>(entries_a_day) - 1;

// The entries of the day that is shown, and which of them stands at the centre.
constinit crui::list<entry, entries_a_day> entries;
constinit crui::state shown_day{crui::counter{today}};
constinit crui::state chosen{crui::counter{1}};

// How far the entry that runs has passed. One entry runs at a time, so it is one value of the
// watch and no field of a row: the clock would write it, and here it stands still.
constinit crui::state passed{crui::length{65 * pct}};

constinit crui::computed day_name{
  [](crui::counter d) { return days[static_cast<std::size_t>(d.value)].name; }, shown_day
};
//! [days]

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
constinit crui::state pan{place_of(1) * px};
constinit crui::state window_x{side * px};
//! [place]

//! [move]
void mark(int at, bool is_chosen) {
  entries.update(static_cast<std::size_t>(at), [&](entry& e) { e.chosen = is_chosen; });
}

// The list comes to rest with the choice at the centre. A newer move takes over from where the
// list stands. The task belongs to the whole program: it ends when the list is there.
crui::task<> rest(int at) {
  co_await crui::animate(pan, place_of(at) * px, *tok.duration.settle, *tok.ease.out);
}

// The list rests on the choice again also when the choice stays: a finger may have moved it.
void choose(int at) {
  const int to = at < 0 ? 0 : at > last ? last : at;
  if (to != chosen.get().value) {
    mark(chosen.get().value, false);
    chosen = crui::counter{to};
    mark(to, true);
  }
  crui::spawn(rest(to));
}

// A step of the bezel is the next entry.
void turned(crui::counter steps) { choose(chosen.get().value + steps.value); }

// The entry nearest to the centre when the list stands at `place`.
constexpr int nearest(int place) { return (place + top + pitch / 2) / pitch; }

// How far the list runs on when the finger left it at `speed`. The product is worked out in 64
// bits: a speed is a whole number of 32 bits, and the time has no limit here.
constexpr std::int64_t milliseconds = 1000;
constexpr int carried(crui::per_second speed) {
  const std::int64_t way = std::int64_t{speed.value} * tok.duration.carry->ms / milliseconds;
  return static_cast<int>(way);
}
static_assert(carried({std::numeric_limits<std::int32_t>::max()}) > 0);
static_assert(carried({std::numeric_limits<std::int32_t>::min()}) < 0);

// A finger on the window moves the list freely, between its first and its last entry. When it
// leaves, the list comes to rest on the entry nearest to where its speed would carry it. The
// task belongs to the window: it ends with the page.
crui::task<> follow_the_finger(crui::obj window) {
  for (;;) {
    const crui::drag_speed left_at = co_await crui::dragged(
      window, {.y = crui::against_finger(pan, place_of(0) * px, place_of(last) * px)}
    );
    choose(nearest(pan.get().raw() + carried(left_at.y)));
  }
}
//! [move]

//! [day]
void show(int which) {
  entries.clear();
  for (const entry& e : days[static_cast<std::size_t>(which)].entries)
    static_cast<void>(entries.push_back(e));  // the list has room for a day
  shown_day = crui::counter{which};
  mark(chosen.get().value, true);
}

// The day changes in two halves: the list leaves to one side, then the other day comes in from
// the other. A later day comes from the right. The entry at the centre keeps its place in the
// day. The task belongs to the whole program and moves only states and the list, which live as
// long as the program: a wearer who leaves the agenda half-way finds the new day when they come
// back. With the page as its owner it would end there, with the window off the face.
constinit bool day_changes = false;
crui::task<> change_day(int to, int way) {
  day_changes = true;
  co_await crui::animate(window_x, (side - way * across) * px, *tok.duration.day, *tok.ease.out);
  show(to);
  window_x = (side + way * across) * px;
  co_await crui::animate(window_x, side * px, *tok.duration.day, *tok.ease.out);
  day_changes = false;
}

// A swipe to the left is the next day, one to the right the day before.
void swiped_aside(crui::swipe way) {
  const int by = way == crui::swipe::left ? 1 : way == crui::swipe::right ? -1 : 0;
  const int to = shown_day.get().value + by;
  if (by == 0 || to < 0 || to > last_day || day_changes) return;
  crui::spawn(change_day(to, by));
}
//! [day]

//! [row]
// The row of an entry. An entry that is over is an outline, the one that runs has a bar along
// its foot, and the one at the centre a border and bright text.
constexpr auto entry_row = crui::group(
  {
    .checked      = crui::bind(&entry::over),
    .clickable    = false,
    .scrollable   = false,
    .state_user_1 = crui::bind(&entry::chosen),
    .style        = crui::look<"entry">,
  },
  crui::label({.text = crui::bind(&entry::title), .style = crui::look<"entry-text"> | label_text}),
  crui::label({.text = crui::bind(&entry::note), .style = crui::look<"entry-text"> | caption_text}),
  crui::group(
    {
      .clickable     = false,
      .hidden        = crui::bind(&entry::waits),
      .ignore_layout = true,
      .scrollable    = false,
      .style         = crui::look<"entry-passed">,
    },
    crui::group({
      .clickable  = false,
      .scrollable = false,
      .width      = crui::bind(passed),
      .style      = crui::look<"entry-passed-fill">,
    })
  )
);
//! [row]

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
  crui::group(
    {.clickable = false, .scrollable = false, .style = crui::look<"agenda-side">},
    crui::label({
      .align = "center",
      .text  = crui::bind(day_name),
      .style = crui::look<"agenda-day"> | label_text |
               crui::style({.transform_rotation = crui::raw(-90 * deg)}),
    })
  ),
  crui::group({.scroll_dir = "none", .style = crui::look<"edge">, .on_swiped = &swiped_down}), now
);
//! [agenda]

}  // namespace

// The day's entries are there, and the finger is followed, from the moment the page is built.
void start(crui::held<agenda> page) {
  show(shown_day.get().value);
  const auto window = page->get<"window">();
  crui::spawn(follow_the_finger(window), window);
}

constinit const crui::page agenda_page = crui::page_of<agenda, {.on_shown = &start}>;

int agenda_day() { return shown_day.get().value; }
int agenda_entry() { return chosen.get().value; }

}  // namespace watch
