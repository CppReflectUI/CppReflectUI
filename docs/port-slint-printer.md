# Port walkthrough: the Slint printer panel

A touch panel for a printer, ported from a Slint demo to CppReflectUI with the same screens and the same behaviour.
This page shows the result, how the port is organised, what differs from the original, and which choices were made.

![The home page of the printer panel: a side bar, four colored actions (Print, Scan, Copy, USB) and the printing queue](media/printer-home.png)

![The Copy page: copies, color or grayscale, four choices and a start button](media/printer-copy.png)

## What the original is

The original is the printer demo in `demos/printerdemo` of the Slint repository.
This page follows [commit f3c4537](https://github.com/slint-ui/slint/tree/f3c4537/demos/printerdemo) of 2026-11-15.
It is MIT licensed, Copyright © SixtyFPS GmbH <info@slint.dev>, and the design is by Matthias Grimme.
[NOTICE.md](../examples/ports/slint/printer/NOTICE.md) lists what the port takes from it.
The short Slint excerpts below are quoted from that commit under the same licence.

The demo is one window of 772 x 504 pixels.
It has 21 `.slint` files with 2175 lines, and four themes that a menu in the side bar switches.
A side bar leads to three pages: home, settings and ink levels.
The home page has four actions and the print queue.
Print, Scan, Copy and USB are sub-pages that open over the home page.
The original keeps all four in the home page and moves each off screen with its `x` property.
Only the Print page animates that move, so the other three appear at once.

The port has the same screens and the same behaviour.
It is about 1800 lines of C++, with its screenshot tool and window, and a token file of about 470 lines.
The test `ports_printer` shows every page on each push and compares it with a reference picture.
The two pictures above are written by the test `ports_printer_shot`, which runs the port's own screenshot tool.
On LVGL v9.6.1, the tests `ports_printer_picture_home` and `ports_printer_picture_copy` fail when a picture here differs from what the port draws.

## Build and run

```sh
cmake --preset host-v96 && cmake --build --preset host-v96 --target printer_shot
build/host-v96/examples/ports/slint/printer/printer_shot <directory>
```

`printer_shot` needs no display.
It writes one PNG file for each page.
A window needs SDL2: the [README of the port](../examples/ports/slint/printer/README.md) says how to build it.

## How the port is organised

| In the Slint demo | In the port |
|---|---|
| `MainWindow` in `printerdemo.slint` | `shell.cpp`: the window, the side bar and the places where pages show |
| One component for each page in `pages/` | One file for each page: `home_page.cpp`, `copy.cpp`, `ink_page.cpp` and the others |
| Components in `components/`, such as `SpinBox` | `parts.hpp`: C++ functions that return a piece of tree |
| `DemoPalette` and `ComponentTheme` in `common.slint` | `tokens.json` |
| The global `PrinterState` | `state.hpp` |
| `if page == ...` in the window | `crui::shown` in `shell.cpp` |
| The global `PrinterQueue` | `queue.cpp` and `queue_column.hpp` |

### Tokens

The colors, sizes and times of the original sit in `DemoPalette` and `ComponentTheme`.
In the port they are `tokens.json`, a W3C Design Tokens file of about 90 tokens.
It holds colors, radii, spaces, durations, curves and eight type styles.

`ui.hpp` embeds the file and the compiler reads it.
CMake gives the compiler `--embed-dir`, so that `#embed` finds the file.

<!-- snippet: examples/ports/slint/printer/ui.hpp tokens -->
```cpp
constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = crui::tokens<tokens_json>;
```

A style takes tokens only.
A page writes `tok.sidebar.active`, never a hex color, and a wrong token name stops the build.

### State

`PrinterState` of the original holds the page and the sub-page that are shown.
The port keeps them in two `crui::state` objects.

<!-- snippet: examples/ports/slint/printer/state.hpp state -->
```cpp
enum class page { home, settings, ink };
enum class subpage { none, print, scan, copy, usb };

inline constinit crui::state<page> active_page{page::home};
inline constinit crui::state<subpage> active_subpage{subpage::none};

inline void open_print() { active_subpage = subpage::print; }
inline void open_scan() { active_subpage = subpage::scan; }
inline void open_copy() { active_subpage = subpage::copy; }
inline void open_usb() { active_subpage = subpage::usb; }
inline void close_subpage() { active_subpage = subpage::none; }
```

A button changes a state by calling a function, as in `.on_clicked = &open_copy`.
State that one kind of page owns, such as the number of copies, lives in `job_options<Kind>`.
It keeps its value while the page is away.

### One file for each page

A page is a constant tree in its own `.cpp` file.
The file gives the shell one `crui::page`, which says how to build the page and how much memory it needs.

<!-- snippet: examples/ports/slint/printer/copy.cpp page -->
```cpp
constexpr page_fonts fonts{type(tok.text.title), type(tok.text.label), type(tok.text.body)};

constexpr auto ui =
  job_page<job_kind::copy>("Copy", "Size", "100%\n75%\n50%", "Start copying", fonts);

}  // namespace

constinit const crui::page copy_page = crui::page_of<ui>;
```

`pages.hpp` declares every page as `extern const crui::page copy_page;`, so the shell compiles none of their trees.
The page's widgets live while the page is shown.
Copy and Scan share `job_page` in `job_page.hpp`, and differ in a few texts.
Their state is `job_options<Kind>`: one template, one state for each kind of page.

The compiler works on one page at a time, with the project's normal limit for constant evaluation.
A change to one page recompiles one file.

### The shell follows the state

The window of the original shows a page with an `if`:

```slint
if PrinterState.active-page == Page.home: home-page := HomePage { }

if PrinterState.active-page == Page.settings: settings-page := SettingsPage { }
```

In Slint, such an element exists only while its condition holds.
In the port `crui::shown` follows the state and shows the page of its value, with an arm for every page, so a new page without an arm stops the build.
The sub-pages slide in over the page and out again: `.enter` and `.leave` are transitions of the page's root.
The holder of the sub-pages takes no clicks itself, so with no sub-page shown a tap reaches the page below.

<!-- snippet: examples/ports/slint/printer/shell.cpp shown -->
```cpp
// A page of another file is checked in that file, on a white ground.
constexpr auto white_pages = crui::contrast_unchecked<"every page is white, as the window is">;

// A sub-page slides in from the right over the page, and out again.
constexpr auto slide_in =
  crui::transition({.x = {page_width * px, 0 * px}}, tok.motion.slide_time, tok.motion.slide);
constexpr auto slide_out =
  crui::transition({.x = {0 * px, page_width * px}}, tok.motion.slide_time, tok.motion.slide);

constexpr auto pages = crui::group(
  {.size = {page_width * px, 100 * pct}, .x = sidebar_width * px, .style = white_pages},
  crui::shown(
    active_page, crui::is<page::home>(home_page), crui::is<page::settings>(settings_page),
    crui::is<page::ink>(ink_page)
  )
);

// Over the page, and not clickable itself: with no sub-page shown, taps reach the page below.
constexpr auto subpages = crui::group(
  {
    .clickable = false,
    .size      = {page_width * px, 100 * pct},
    .x         = sidebar_width * px,
    .style     = white_pages,
  },
  crui::shown(
    active_subpage, {.enter = slide_in, .leave = slide_out}, crui::is<subpage::none>(),
    crui::is<subpage::print>(print_page), crui::is<subpage::scan>(scan_page),
    crui::is<subpage::copy>(copy_page), crui::is<subpage::usb>(usb_page)
  )
);

constexpr auto sidebar = crui::group(
  {
    .flex_align = {"start", "center", "center"},
    .flex_flow  = "column",
    .size       = {sidebar_width * px, 100 * pct},
    .style = {
      .bg_color = tok.sidebar.background,
      .bg_opa   = tok.solid,
      .pad_gap  = tok.space.edge,
      .pad_top  = tok.space.edge,
    },
  },
  side_icon<icons::home>(is_home, &go<page::home>),
  side_icon<icons::settings>(is_settings, &go<page::settings>),
  side_icon<icons::ink>(is_ink, &go<page::ink>)
);

constexpr auto ui = crui::group(
  {
    .size = {window_width * px, window_height * px},
    .style = {
      .bg_color    = tok.window.background,
      .bg_opa      = tok.solid,
      .clip_corner = true,
      .radius      = tok.window.radius,
    },
  },
  pages, subpages, sidebar
);
```

A switch deletes the old page before it builds the new one, unless a transition needs both.
The test `printer_cost` switches from the home page to the settings page this way, and builds both pages at once for comparison.
The peak heap is 102592 bytes with `crui::shown`, and 132312 bytes with both pages.
One page is left after the switch.
During a slide the leaving and the entering sub-page are both alive, in two slots of the size of the largest page, which `crui::shown` takes once from LVGL's heap when the window is mounted.

### The queue

The original shows the queue with a `for` over a model:

```slint
for queue-item[idx] in PrinterQueue.printer-queue: NarrowPrintQueueElement {
```

The port keeps the jobs in a `crui::list` in `queue.hpp`, and both views of the queue are `crui::each` over it.
A job is one row: its title and details are text that the row points to, and its progress is a `crui::counter`.
A change of a job touches the widgets of that job only.
A second of printing sets the status line of the first job and moves nothing else.

<!-- snippet: examples/ports/slint/printer/queue_column.hpp card -->
```cpp
// One card for every job. The dot and the words are blue while the job prints and gray while it
// waits. A tap checks the card, and the checked card shows the details under its title.
constexpr auto printing_dot = crui::group({
  .checked = crui::bind(&job::printing),
  .size    = {8 * px, 8 * px},
  .style = {
    .bg_color = tok.label.tertiary,
    .bg_opa   = tok.solid,
    .radius   = tok.queue.dot,
  },
  .style_checked = {.bg_color = tok.label.secondary},
});

constexpr auto status_line = crui::label({
  .checked       = crui::bind(&job::printing),
  .text          = crui::bind(&job::status),
  .style         = {.text_color = tok.label.tertiary, .text_font = status_font},
  .style_checked = {.text_color = tok.label.secondary},
});

constexpr auto status_row = crui::group(
  {
    .flex_align = {"start", "center", "center"},
    .flex_flow  = "row",
    .size       = {100 * pct, crui::size_content},
    .style      = {.pad_gap = tok.space.gap},
  },
  printing_dot, status_line
);

constexpr auto title_line = crui::label({
  .size  = {100 * pct, crui::size_content},
  .text  = crui::bind(&job::title),
  .style = {.text_color = tok.label.primary, .text_font = small_font},
});

// The details are folded away until the card is checked.
constexpr auto details = crui::group(
  {
    .flex_flow     = "column",
    .size          = {100 * pct, crui::size_content},
    .style         = {.max_height = tok.space.none},
    .style_checked = {.max_height = crui::raw(window_height * px), .pad_top = tok.space.gap},
  },
  detail_line("Job Owner", crui::bind(&job::owner)),
  detail_line("Pages", crui::bind(&job::pages, "{}")), detail_line("Size", crui::bind(&job::size)),
  detail_line("Submitted", crui::bind(&job::submitted))
);

constexpr auto title_and_details = crui::group(
  {
    .flex_flow     = "column",
    .size          = {100 * pct, crui::size_content},
    .state_trickle = true,
  },
  title_line, details
);

constexpr auto card_look = crui::style({
  .bg_color     = tok.queue.card,
  .bg_opa       = tok.solid,
  .border_color = tok.queue.card_border,
  .border_width = tok.control.thin,
  .pad_all      = tok.space.card,
  .pad_gap      = tok.space.gap,
  .radius       = tok.queue.radius,
});

constexpr auto card = crui::group(
  {
    .checkable     = true,
    .flex_flow     = "column",
    .size          = {card_width * px, crui::size_content},
    .state_trickle = true,
    .style         = card_look | original_sizes,
  },
  status_row, title_and_details
);
```

One tree serves both looks of a card.
The dot and the status line are checked while the job prints, and `.style_checked` gives them the blue.
The card is checkable, so a tap checks it, and the details under the title show their height while it is checked.

## Four concepts side by side

### A component

The Slint `SpinBox` owns its value, and its limits are properties.

```slint
export component SpinBox inherits Rectangle {
    in property <int> minimum;
    in property <int> maximum: 100;
    in-out property <int> value;
    in property <string> label <=> label-text.text;
    ...
        IconButton {
            clicked => {
                if (root.value > root.minimum) {
                    root.value -= 1;
                }
            }
```

The port's `spin_box` is a function that returns a piece of tree.
The count is a state in `job_options<Kind>`, and the limits are two small functions.

<!-- snippet: examples/ports/slint/printer/parts.hpp spin_box -->
```cpp
// A number with a button on each side: "Copies  [-] 1 [+]".
template <class Count>
constexpr auto spin_box(
  const char* name, const Count& count, void (*fewer)(), void (*more)(), const auto& font
) {
  return crui::group(
    {
      .flex_align = {"start", "center", "center"},
      .flex_flow  = "row",
      .size       = {item_width * px, control_height * px},
    },
    crui::group(
      {.size = {spin_name_width * px, control_height * px}},
      crui::label({
        .align = "left_mid",
        .text  = name,
        .style = {.text_color = tok.label.primary, .text_font = font},
      })
    ),
    icon_button<icons::minus>(control_height, tok.spinbox.button, tok.spinbox.text, fewer),
    crui::group(
      {
        .size  = {spin_value_width * px, control_height * px},
        .style = {.pad_left = tok.space.card},
      },
      crui::label({
        .align = "left_mid",
        .text  = crui::bind(count, "{}"),
        .style = {.text_color = tok.label.primary, .text_font = font},
      })
    ),
    icon_button<icons::plus>(control_height, tok.spinbox.button, tok.spinbox.text, more)
  );
}
```

<!-- snippet: examples/ports/slint/printer/state.hpp counter -->
```cpp
constexpr crui::counter one_fewer(crui::counter n) {
  return n.value > 1 ? crui::counter{n.value - 1} : n;
}
constexpr crui::counter one_more(crui::counter n) {
  return n.value < 100 ? crui::counter{n.value + 1} : n;
}
```

A function has no state of its own, so its state is an argument.
Components with their own state and slots are planned, and the port does not wait for them.

### A property binding

In Slint a property is an expression, and the text of the color button follows `is-color`:

```slint
TextButton {
    property <bool> is-color: true;
    width: item-width;
    text: is-color ? @tr("Color") : @tr("Grayscale");
    ...
    clicked => {
        is-color = !is-color;
    }
}
```

In the port the flag is a state, and a `crui::computed` makes the word from it.
A label's `.text = crui::bind(color_label)` follows the computed.

<!-- snippet: examples/ports/slint/printer/job_options.hpp color -->
```cpp
  static inline constinit crui::state<crui::counter> count{crui::counter{1}};
  static inline constinit crui::state<bool> in_color{true};
  static inline constinit crui::computed color_label{&color_name, in_color};
```

<!-- snippet: examples/ports/slint/printer/state.hpp color_name -->
```cpp
constexpr const char* color_name(bool color) { return color ? "Color" : "Grayscale"; }
```

### A callback

The Start button of the Copy page adds a job and closes the page:

```slint
IconTextButton {
    colspan: 2;
    ...
    text: @tr("Start copying");
    ...
    clicked => {
        PrinterQueue.start-job(@tr("Copy"));
        PrinterState.active-subpage = SubPage.none;
    }
}
```

In the port a callback is a plain function.
The page gets its functions from `job_options<Kind>`, and the tree takes their addresses: `&options::fewer`.

<!-- snippet: examples/ports/slint/printer/job_options.hpp actions -->
```cpp
  static void fewer() { count.update(&one_fewer); }
  static void more() { count.update(&one_more); }
  static void toggle_color() { in_color = !in_color.get(); }
  static void start() {
    start_job(job_name(Kind));
    close_subpage();
  }
```

### An animation

The ink tubes of the original fill after the page appears.
A timer sets `page-visible` after 30 ms.
Leaving the state `inactive` runs the `out` transition, and the height grows over 750 ms.

```slint
Timer {
    interval: 30ms;
    triggered => {
        self.stop();
        page-visible = true;
    }
}
...
states [
    inactive when !root.page-visible: {
        height: 0;
        out {
            animate height {
                duration: 750ms;
                easing: ease-in-out;
            }
        }
```

The port has no state machine for this.
A task waits 30 ms and then starts one animation for each tube.
The times and the curve are tokens.
The page is the owner of the task, so the task ends when the page is deleted.

<!-- snippet: examples/ports/slint/printer/ink_page.cpp rise -->
```cpp
// The ink rises to its level, a moment after the page appears.
crui::task<> fill(crui::obj ink, int level) {
  co_await crui::animate(
    ink, {.height = {0 * px, tube_height * level / 100 * px}}, tok.motion.ink_time, tok.motion.ink
  );
}

crui::task<> rise(crui::obj a, crui::obj b, crui::obj c, crui::obj d) {
  co_await crui::sleep(tok.motion.ink_delay);
  crui::spawn(fill(a, levels[0]), a);
  crui::spawn(fill(b, levels[1]), b);
  crui::spawn(fill(c, levels[2]), c);
  crui::spawn(fill(d, levels[3]), d);
}
```

## What differs from the original

| What | Why |
|---|---|
| Gradients run vertically or horizontally. The original's tiles run at 135 degrees, and its color button has four stops. | A style takes two colors and a direction. |
| Only the Gradient theme is ported, and the side bar has no theme menu. The original has three more themes. | The port was written before a display could follow a state: `display.follow` now switches themes in place ([Themes](themes.md#a-display-that-follows-a-state)), and the other themes are not ported yet. |
| The settings page has no translations. | `@tr` has no counterpart yet. |
| Every sub-page slides in. In the original source only the Print page animates its position. | One `crui::shown` serves all four sub-pages. |
| The ink tubes have no line at the surface of the ink. | The port does not draw it. |
| Pause does nothing. | It does nothing in the original either. |

## What a page costs to compile

Measured on <!-- number: measured.date -->2026-12-02<!-- /number --> with GCC 16 and [docs_measure.py](https://github.com/CppReflectUI/CppReflectUI/blob/main/tools/docs_measure.py), at the project's normal limit for constant evaluation.
The cost is the instructions of the compiler, and the memory is its peak.

| File | G instructions | Memory |
|---|---|---|
| `copy.cpp` | <!-- number: measured.printer_copy.g|0 -->236<!-- /number --> | <!-- number: measured.printer_copy.peak_gb|1 -->1.6<!-- /number --> GB |
| `scan.cpp` | <!-- number: measured.printer_scan.g|0 -->235<!-- /number --> | <!-- number: measured.printer_scan.peak_gb|1 -->1.4<!-- /number --> GB |
| `print_page.cpp` | <!-- number: measured.printer_print_page.g|0 -->326<!-- /number --> | <!-- number: measured.printer_print_page.peak_gb|1 -->1.4<!-- /number --> GB |
| `usb_page.cpp` | <!-- number: measured.printer_usb_page.g|0 -->238<!-- /number --> | <!-- number: measured.printer_usb_page.peak_gb|1 -->2.5<!-- /number --> GB |
| `home_page.cpp` | <!-- number: measured.printer_home_page.g|0 -->378<!-- /number --> | <!-- number: measured.printer_home_page.peak_gb|1 -->2.3<!-- /number --> GB |
| `settings_page.cpp` | <!-- number: measured.printer_settings_page.g|0 -->233<!-- /number --> | <!-- number: measured.printer_settings_page.peak_gb|1 -->2.2<!-- /number --> GB |
| `ink_page.cpp` | <!-- number: measured.printer_ink_page.g|0 -->183<!-- /number --> | <!-- number: measured.printer_ink_page.peak_gb|1 -->1.6<!-- /number --> GB |
| `shell.cpp` | <!-- number: measured.printer_shell.g|0 -->77<!-- /number --> | <!-- number: measured.printer_shell.peak_gb|1 -->0.5<!-- /number --> GB |
| `queue.cpp` | <!-- number: measured.printer_queue.g|0 -->15<!-- /number --> | <!-- number: measured.printer_queue.peak_gb|1 -->0.3<!-- /number --> GB |

The files add up to about <!-- number: measured.derived.printer_sum_g|0 -->1920<!-- /number --> G instructions.
Plan for this: keep each page in its own file, build with several jobs, and give the build machine memory for the largest page (<!-- number: measured.derived.printer_largest_gb|1 -->2.5<!-- /number --> GB).
Several jobs at once multiply the memory.

## What it costs

The first column is the port at commit `747c741`, before it used `crui::list` and `crui::each`.
The second is the port at commit `d0df2dd`, as it was then.
The first column was measured on 2026-11-17 on one machine in one sitting, with LVGL v9.6.0 and GCC 16.2, with the same test and the same four jobs in the queue, and is kept as it was.
The rows of heap, widgets and compile cost of the second column were measured again on <!-- number: measured_run.date -->2026-12-02<!-- /number --> with the test `printer_cost` and [docs_measure.py](https://github.com/CppReflectUI/CppReflectUI/blob/main/tools/docs_measure.py); the row of constant evaluation seconds is still the one of 2026-11-17.

| What | Before | After |
|---|---|---|
| Lines of C++ in the port, without the screenshot tool and the window | 1326 | 1244 |
| Heap in use after the home page is shown | 48544 bytes | <!-- number: measured_run.printer_cost.heap_home -->42,648<!-- /number --> bytes |
| Heap in use after the Print page is open too | 89128 bytes | <!-- number: measured_run.printer_cost.heap_print -->83,784<!-- /number --> bytes |
| Widgets with the Print page open | 258 | <!-- number: measured_run.printer_cost.widgets_print -->252<!-- /number --> |
| A second of printing: widgets deleted, widgets made | 196, 196 | 0, 0 |
| A job is added: widgets deleted, widgets made | 196, 245 | 0, <!-- number: measured_run.printer_cost.job_added_made -->52<!-- /number --> |
| A job is cancelled: widgets deleted, widgets made | 245, 196 | <!-- number: measured_run.printer_cost.job_cancelled_deleted -->52<!-- /number -->, 0 |
| Switch home to settings, deleting first: peak heap above an empty host | 14616 bytes | <!-- number: measured_run.printer_cost.shown_peak_above_empty -->15,312<!-- /number --> bytes |
| The same by assigning the new page: peak heap above an empty host | 46288 bytes | <!-- number: measured_run.printer_cost.both_pages_above_empty -->44,784<!-- /number --> bytes |
| Compile of the port's sources: instructions | 2340 billion (10 files) | <!-- number: measured.derived.printer_sum_g|0 -->1920<!-- /number --> billion (9 files) |
| Compile of the port's sources: constant evaluation | 136.7 s | 124.5 s |
| Compile, the largest file: peak memory | 2.7 GB (`queue_view.cpp`) | <!-- number: measured.derived.printer_largest_gb|1 -->2.5<!-- /number --> GB (`usb_page.cpp`) |

Reproduce the heap and widget rows with the test `printer_cost`.
For the before column, copy `tests/printer_cost.cpp` into a checkout of `747c741`, and add it to `tests/CMakeLists.txt`.
Count the lines with `wc -l` over the `.cpp` and `.hpp` files of `examples/ports/slint/printer`, minus `shot.cpp` and `window.cpp`.
Compile with `python3 tools/compile_report.py build/host-v96 <the sources of the port> --table`.

What the table says:

- The heap after a page is smaller, and the churn is gone.
  A change of a job touches the widgets of that job, so a second of printing no longer deletes and makes every card.
- The widgets made are the allocations that a change causes.
  LVGL's heap does not count its calls, so the test counts widgets, and each widget is several heap blocks.
- The queue holds its jobs in a fixed array, and the text of a job is not copied.
  It makes no allocation of its own.
- The order of a page switch is about the same cost as before.
  Deleting the old page first keeps the peak at the larger of the two pages.
  Assigning the new page first would hold both, about 30 kB more here.
- The compile is cheaper in instructions, and the largest file needs more memory.
  The home page nests the queue column in its own tree, so two files become one.
  The peak memory of one file moves by a gigabyte from run to run on this machine, so read it as a rough size.

## Memory on the device

`app.heap()` tells you what a mounted page really takes: see [the decisions you must make](from-slint.md#decisions-you-must-make).
On a Cortex-M4, LVGL's heap takes about 200 bytes for a label or a button, and 11064 bytes for a list of 51 widgets.
These numbers are in `docs/research/memory.md`.

## The choices that were made

| Decision | The port | The option not taken | Why |
|---|---|---|---|
| How many trees | One tree for each page, in its own file | One tree for the whole window | The compiler works on one page at a time |
| When a page has widgets | Mounted when shown, deleted when it goes | All pages mounted and moved off screen, as the original does for its sub-pages | A page that is not shown has no widgets |
| Reusable parts | C++ functions in `parts.hpp` | Waiting for components with their own state | Components are planned and not built |
| Where state lives | In `job_options<Kind>` for Copy, Scan and USB, in the page's file for one page, or in `state.hpp` when pages share it | State inside a component made with the page | Components with state are planned. A page's state keeps its value while the page is away |
| The queue | A `crui::list` of jobs, shown by `crui::each` | Mount a card for each job again on a change | A change touches the widgets of its own job |
| Fonts | Made in the file that uses them, with `crui::typeface` | One file that makes every size | A page pays compile time only for the sizes it shows, and a size is one font in memory |
| Icons | PNG files decoded by the compiler, tinted by a token | SVG on the device, one picture for each color, an icon font ([Icons](icons.md)), or an A8 mask that a style tints (`crui::mask_file`) | The device needs no decoder, and one picture serves every color |
| Photos | `crui::encoded_image`: the JPEG stays a file | `crui::image_file`: decoded by the compiler | A photo of 314 x 362 pixels is far above the compiler's limit of 16384 pixels |
| Themes | One theme, Gradient | All four themes | The port was written before a display could follow a state: `display.follow` now switches themes in place ([Themes](themes.md#a-display-that-follows-a-state)), and the other themes are not ported yet |

The icons were SVG files in the original and are PNG files in the port.
The one icon with its color in the picture is the arrow in `images/down.png`.

## Your turn

[Coming from Slint](from-slint.md) has the steps for your own port and the decisions you must make.
[Themes](themes.md), [fonts](fonts.md) and [images](images.md) cover the parts that a port uses most.
