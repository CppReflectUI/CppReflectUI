# Lists

A list shows a row template once for each row of a `crui::list`, and a change touches only the widgets of its own row.

Header: `<crui/list.hpp>`

![A playlist of four tracks on a dark screen; Northern Lights is selected in blue](media/lists.png)

## The smallest example

The rows are data: a struct for one row, and a list with room for a fixed number of them.

<!-- snippet: examples/lists/main.cpp model -->
```cpp
struct track_id {
  int value;
};

struct track {
  track_id id;  // names the row
  const char* title;
  crui::counter plays;
};

constinit crui::list<track, 8> tracks;       // room for eight rows
constinit crui::state current{track_id{0}};  // the selected row; no track has the id 0
```

`crui::each(tracks, &track::id, track_row)` puts one `track_row` into the tree for each row. The rows go where `crui::each` stands: here in a column, from top to bottom. The braces before the row hold its options, such as the selected row: `crui::each(tracks, &track::id, {.selected = crui::bind(current)}, track_row)`.

<!-- snippet: examples/lists/main.cpp tree -->
```cpp
constinit crui::computed has_tracks{
  [](crui::counter n) { return n.value > 0; },
  tracks.count(),
};

// Shown while the list is empty.
constexpr auto empty_note = crui::label({
  .hidden = crui::bind(has_tracks),
  .text   = "No tracks",
  .style  = {.text_color = tok.color.quiet},
});

// One row per track; the selected one is checked.
constexpr auto track_list = crui::group(
  {
    .flex_flow = "column",
    .size      = {100 * pct, crui::size_content},
    .style     = {.pad_gap = tok.space.gap},
  },
  crui::each(tracks, &track::id, {.selected = crui::bind(current)}, track_row)
);

// Groups: boxes without the theme's look, laid out as columns.
constexpr auto ui = crui::group(
  {
    .flex_flow = "column",
    .size      = {320 * px, 240 * px},
    .style = {
      .bg_color = tok.color.screen,
      .bg_opa   = tok.opacity.opaque,
      .pad_all  = tok.space.edge,
      .pad_gap  = tok.space.gap,
    },
  },
  empty_note, track_list
);
```

Once the tree is mounted, a change of the list builds the widgets. `assign` fills it from one constant array of rows.

<!-- snippet: examples/lists/main.cpp fill -->
```cpp
  if (!tracks.assign(playlist)) return 2;  // builds a row for each track: full, or no memory
```

## How it works

A `crui::list<T, N>` holds up to N rows of type T, in memory of its own. N is fixed at compile time, so the list never takes heap.

A row keeps its address from the moment it is added until it is erased. A move or an insert shifts small numbers, never the rows.

A key names each row. It is a field of the row: a struct with one member, or an enum. Two rows never have the same key.

`crui::each` is a node of the constant tree that builds no widget of its own. Its rows become children of the widget that holds it.

The list tells each view what changed: a row inserted, erased, moved or changed, or all rows replaced. The view then builds, deletes, moves or sets the widgets of that one row.

A row template is a constant tree like any other, so all rows share its styles from read-only memory.

## What you can do

### Show the fields of a row

`crui::bind(&track::title)` makes a property follow a field of the row. A text field is shown without a copy, since the row stays at one address. A number field needs a format, as a state does.

<!-- snippet: examples/lists/main.cpp row -->
```cpp
// One row: a button that is checked while it is the selected one. state_trickle hands that
// state to the labels, which style themselves for it.
constexpr auto track_row = crui::button(
  {
    .flex_align    = {"start", "center", "center"},
    .flex_flow     = "row",
    .state_trickle = true,
    .width         = 100 * pct,
    .style = {
      .bg_color = tok.color.row,
      .height   = tok.size.target,
      .pad_all  = tok.space.edge,
      .radius   = tok.radius.row,
    },
    .style_checked = {.bg_color = tok.color.selected},
  },
  crui::label({
    .flex_grow     = 1,
    .text          = crui::bind(&track::title),
    .style         = {.text_color = tok.color.text},
    .style_checked = {.text_color = tok.color.on_selected},
  }),
  crui::label({
    .text          = crui::bind(&track::plays, "{} plays"),
    .style         = {.text_color = tok.color.quiet},
    .style_checked = {.text_color = tok.color.on_selected},
  })
);
```

A field holds what a state holds. That is a text (`const char*`, `std::string` or a character array), a quantity, a length, a named value, an enum, a bool, a color or a pointer.

### Fill the list

The rows to start with are one constant array. `assign` replaces all rows with copies of them.

<!-- snippet: examples/lists/main.cpp rows -->
```cpp
// The playlist to start with, in one constant.
constexpr track playlist[] = {
  {{4}, "Overture", crui::counter{0}},
  {{1}, "Intro", crui::counter{3}},
  {{2}, "Northern Lights", crui::counter{1}},
  {{3}, "Harbour", crui::counter{12}}
};
```

`assign`, `insert` and `push_back` return `std::expected`. `crui::list_error::full` says the list has no room; then nothing changed. `crui::list_error::out_of_memory` says LVGL had no memory for the widgets of a row.

### Change one row

<!-- snippet: examples/lists/main.cpp changes -->
```cpp
void play(std::size_t row) {
  tracks.update(row, [](track& t) { ++t.plays; });  // that row's labels are set again
}
```

<!-- snippet: examples/lists/main.cpp move -->
```cpp
  play(2);
  tracks.move(3, 1);      // Harbour moves up, with its widgets
  current = track_id{2};  // selects Northern Lights
```

| Call | What the views do |
|---|---|
| `insert(i, row)`, `push_back(row)` | Build the widgets of the new row, at its place |
| `erase(i)` | Delete the widgets of that row |
| `move(from, to)` | Move the widgets of that row |
| `update(i, f)` | Set the bound properties of that row again; a new key makes a new row |
| `assign(rows)` | Keep the widgets of every key found again, and move them into place |
| `clear()` | Delete the widgets of all rows |

An index out of range breaks a precondition. So does a change of the list while its views follow another change.

### Count the rows

`tracks.count()` is the number of rows as a `crui::state<crui::counter>`. In the tree above, a computed of it hides the label "No tracks".

### Select a row

`.selected = crui::bind(current)` makes a state of the key's type follow the selected row. A click on a row selects it, and so does the focus. Setting the state from code selects too.

The selected row has LVGL's `checked` state, so `.style_checked` styles it. `.state_trickle = true` hands that state to the children of a node.

A row that is a button joins the default group, so the keys move the selection. A row that goes leaves the selection as it was.

### Start work for a row

`.on_row = &start` in the options of `crui::each` is called with each row that is built, and its value. A task started there with `crui::spawn(work, row)` ends when the row goes. `crui::row_view<track_row>{row}.get<"title">()` finds a widget of the row by an id of its template, with no memory of its own. The printer's queue starts a task for each card, `crui::each(queue, &job::id, {.on_row = &start_card}, card)`, that waits for a tap on the card's delete button:

<!-- snippet: examples/ports/slint/printer/print_page.cpp on_row -->
```cpp
void start_card(crui::obj row, const job& j) {
  crui::spawn(delete_on_tap(crui::obj{crui::row_view<card>{row}.get<"delete">().raw()}, j.id), row);
}
```

### Show a long list in a window

`crui::each` builds the widgets of every row. A list of hundreds of rows on a small display is shown with `crui::each_visible`: the widget that holds it is a window, and it keeps the widgets of the rows the window shows and of no other.

![Days 200 to 204 of a year as dark rows; the top edge cuts day 200](media/long_list.png)

The list has no key here, and where it stands is a state of a length:

<!-- snippet: examples/long_list/main.cpp model -->
```cpp
struct day {
  crui::counter number;
  const char* weekday;
};

constexpr int days = 365;
constinit crui::list<day, days> year;
constinit crui::state pan{0 * px};  // how far the list has moved
```

The options say three things. `.at` is the state: row 0 starts that far above the window's top, so a larger number moves the list up. `.row_size` is the way from the start of one row to the start of the next, in pixels. `.rows` is how many rows are kept: as many as the window shows at once, with the one its edges cut while the list moves.

<!-- snippet: examples/long_list/main.cpp window -->
```cpp
constexpr int row    = tok.size.row->raw();
constexpr int window = tok.size.window->raw();
// Five rows fit the window, and while the list moves its edges cut a sixth.
constexpr int kept = window / row + 1;

constexpr auto day_row = crui::group(
  {
    .size = {100 * pct, (row - tok.space.between->raw()) * px},
    .style = {
      .bg_color = tok.color.row,
      .bg_opa   = tok.opacity.opaque,
      .pad_all  = tok.space.edge,
      .radius   = tok.radius.row,
    },
  },
  crui::label({
    .align = "left_mid",
    .text  = crui::bind(&day::number, "Day {}"),
    .style = {.text_color = tok.color.text},
  }),
  crui::label({
    .align = "right_mid",
    .text  = crui::bind(&day::weekday),
    .style = {.text_color = tok.color.quiet},
  })
);

constexpr auto ui = crui::group(
  {
    .size = {tok.size.across, tok.size.window},
    .style =
      {.bg_color = tok.color.screen, .bg_opa = tok.opacity.opaque, .pad_hor = tok.space.edge},
  },
  crui::each_visible(year, {.at = crui::bind(pan), .row_size = row * px, .rows = kept}, day_row)
);
```

The kept rows are built once, at the mount. Setting the state moves them, and a row that comes into the window takes the widgets of the one that left: its bound fields are set, and nothing is built or deleted.

<!-- snippet: examples/long_list/main.cpp move -->
```cpp
  // Day 200 a third of a row above the window's top: the widgets are the same six.
  constexpr int first = 199;
  pan                 = (first * row + row / 3) * px;
```

A move over time is an animation of the state, `co_await crui::animate(pan, to, 220 * ms)`, as for any state of one number: see [Animation](animation.md#a-state-that-moves). A turn of an encoder or a swipe that moves the list by one row is a handler that starts such a move.

A change of the list reaches the window as it reaches `crui::each`: `update()` sets the widgets of that row again if the window shows it, and an insert, an erase or a move shows the rows that now stand in the window. Before the first row and after the last the window is empty.

The rows stand from the window's top downward, each the row template's own size. The window places them itself, so a layout of the widget that holds them does not move them, and the window does not scroll: only the state moves the list.

A handler of a row may move the list while the window sets the row: the window then shows the place the state has in the end. It must not change the list then, as under `crui::each`: that breaks the list's precondition.

A label shows a text of its row where it lies, with no copy. A kept widget that shows no row any more shows an empty row, so a row that goes takes no text from under a widget.

## What the compiler checks

A key must say what it is. A plain `int` is refused:

<!-- snippet: tests/fail/each_plain_key.cpp -->
```cpp
#include <crui/list.hpp>
#include <crui/crui.hpp>
struct track {
  int id;
  const char* title;
};
constinit crui::list<track, 4> tracks;
constexpr auto ui = crui::column(crui::each(tracks, &track::id, crui::label()));
```

<!-- message: each_plain_key -->
```text
error: static assertion failed: crui: a key names one row, and is compared as a state compares its value. Give it a named type, `struct track_id { int value; };`, or an enum. To allow plain integers, set rules.raw_integer_state in the settings.
```

A widget holds one `crui::each` at most:

<!-- snippet: tests/fail/each_twice_in_one_widget.cpp -->
```cpp
#include <crui/list.hpp>
#include <crui/crui.hpp>
struct track_id {
  int value;
};
struct track {
  track_id id;
};
constinit crui::list<track, 4> tracks;
constexpr auto ui = crui::column(crui::each(tracks, &track::id, crui::label()), crui::each(tracks, &track::id, crui::label()));
```

<!-- message: each_twice_in_one_widget -->
```text
error: static assertion failed: crui: a widget holds at most one crui::each. Put each one in a widget of its own: crui::column(crui::each(a, &row::id, row)), crui::column(crui::each(b, &row::id, row)).
```

A field binding belongs in a row template:

<!-- snippet: tests/fail/row_field_outside_each.cpp -->
```cpp
#include <crui/list.hpp>
#include <crui/crui.hpp>
struct track {
  const char* title;
};
constexpr auto ui = crui::column(crui::label({.text = crui::bind(&track::title)}));
void f(crui::obj screen) { crui::mount<ui>(screen); }
```

<!-- message: row_field_outside_each -->
```text
error: static assertion failed: crui: crui::bind(&T::field) follows a field of a row, and this node is not in a row. Use it in the row template of crui::each: crui::each(tracks, &track::id, crui::label({.text = crui::bind(&track::title)})).
```

These mistakes stop the build too, each with a test of its own in `tests/fail/`:

- two row templates in one `crui::each` (`each_two_rows`), or none (`each_without_row`);
- a key that is a member of another row type (`each_key_of_another_row`);
- a field of a plain integer (`row_field_plain_int`), or a `std::string_view` field (`row_field_string_view`);
- a member function in place of a field (`row_field_function`);
- a field that the property cannot show (`row_field_wrong_property`);
- a `.selected` state of another type than the key (`each_selected_wrong_type`);
- an id that the row template does not have (`row_view_unknown_id`).

For a window on a list the compiler also refuses:

- no state for the list's place, or a state that is no length (`each_visible_no_place`, `each_visible_place_wrong_type`);
- a row size that is no number of pixels, or none (`each_visible_row_size`);
- no number of kept rows (`each_visible_no_rows`);
- a call with no options, or with a row template that is no widget (`each_visible_no_options`, `each_visible_row_not_a_tree`);
- a row template whose own widget sets `.y` or `.align`, because the window places its rows (`each_visible_row_placed`, `each_visible_row_aligned`);
- a row type that cannot be made without arguments: a kept widget that shows no row shows an empty one (`each_visible_row_no_default`).

## What it costs

| Cost | What we know | Where it comes from |
|---|---|---|
| Processor time | A change builds, moves or deletes the widgets of one row. When a job was added to the printer's queue of six, the port's own loop built all six cards again and `crui::each` built none. | [lists.md](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/lists.md), measured 2026-11-17 |
| RAM | The list is a global of N rows and takes no heap. A row takes the heap of its widgets: <!-- number: measured_run.lists.row_each_bytes -->960<!-- /number --> bytes for two labels on a 64-bit host. A view of a list of 20 keeps <!-- number: measured_run.lists.view_of_20_bytes -->208<!-- /number --> bytes. | [tests/lists.cpp](https://github.com/CppReflectUI/CppReflectUI/blob/main/tests/lists.cpp), measured <!-- number: measured_run.date -->2026-12-02<!-- /number --> |
| ROM | One list with `crui::each` and five kinds of change: 4260 bytes of code at `-Os` on a 64-bit host. A second list in the same file: 1384 bytes more. | [lists.md](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/lists.md), measured 2026-11-17 |
| Stack | not measured yet | not measured yet |
| Compile time | `<crui/list.hpp>` adds less than 0.2 G instructions to a file (the spread of the runs), against <!-- number: measured.derived.core_g|1 -->9.6<!-- /number --> G for the core alone. A row template costs what the same widgets cost written out. | [docs_measure.py](https://github.com/CppReflectUI/CppReflectUI/blob/main/tools/docs_measure.py), measured <!-- number: measured.date -->2026-12-02<!-- /number --> |

## Rules

<!-- rules: no-boilerplate-4 fast-run-1 fast-run-2 fast-run-3 checked-5 fast-build-1 -->
- [`no-boilerplate-4`](rules.md#no-boilerplate-4): Show rows that change with `crui::each` over a `crui::list`, and change the list, never the widgets.
- [`fast-run-1`](rules.md#fast-run-1): Keep states, lists and mounted trees in `constinit` globals or in variables: CppReflectUI takes no heap for them.
- [`fast-run-2`](rules.md#fast-run-2): Change one row with `insert`, `erase`, `move` or `update`; never clear and fill a list again to change it.
- [`fast-run-3`](rules.md#fast-run-3): Show a text field of a row through `crui::bind`; do not copy it into a buffer of your own.
- [`checked-5`](rules.md#checked-5): Handle the `std::expected` that `crui::mount`, `insert` and `assign` return: a full list or a heap without room is a value, not a crash.
- [`fast-build-1`](rules.md#fast-build-1): Include `<crui/crui.hpp>` and the header of each feature the file uses; include `<crui/all.hpp>` only in a first program.
<!-- rules: end -->

## Limits

- A list holds at most N rows. `crui::each` builds the widgets of every row, also of rows scrolled out of sight; `crui::each_visible` builds the kept rows only.
- A window on a list moves from top to bottom, has rows of one size, follows a state and not the finger, and has no selected row and no `.on_row` yet.
- A view cannot sort or filter a list: it shows the rows in the list's order.
- A row template cannot hold a node that keeps run-time storage, such as a `crui::one_of` (`each_row_storage`, `each_visible_row_storage`).
- The keys move the focus in the order the rows were built, which an insert or a move does not change.
- A row template that follows `.selected` cannot set `.checked` from a field too (`each_selected_and_checked`).

What is planned for lists is on the [status page](https://cppreflectui.github.io/status.html).

## Names

`<crui/list.hpp>` declares `crui::list`, `crui::list_error`, `crui::each`, `crui::each_visible` with its `crui::visible_options`, `crui::row_view` and the `crui::bind` of a field, as [headers.json](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/reference/headers.json) lists them. The properties a row template can set, and the names in quotes they take, are in the reference data: [lvgl-v9.6.1.json](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/reference/lvgl-v9.6.1.json).
