# CppReflectUI

[![CI](https://github.com/CppReflectUI/CppReflectUI/actions/workflows/ci.yml/badge.svg)](https://github.com/CppReflectUI/CppReflectUI/actions/workflows/ci.yml)
[![Licence: MIT](https://img.shields.io/github/license/CppReflectUI/CppReflectUI)](LICENSE)

A C++26 framework over [LVGL](https://github.com/lvgl/lvgl) for embedded user interfaces. A screen is a tree that the compiler checks, and widgets follow typed state.

Public preview: GCC 16.2 or newer only.

| [![The watch face: the time 10:09, the date and three values inside a ring](docs/media/watch-face.png)](docs/watch.md) | [![The launcher: tiles with icons on a grid, the stopwatch at the centre](docs/media/watch-applications.png)](docs/watch.md) | [![A map of an invented town with a dot at its centre](docs/media/watch-map.png)](docs/watch.md) |
|---|---|---|

[A watch on a round display](docs/watch.md), written with CppReflectUI: [try it on your desk, or build it on a board](#a-watch-on-a-round-display).

<!-- snippet: examples/quick_start/main.cpp readme -->
```cpp
// The look of the program: the compiler checks with it that every text can be read.
template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark>;

constinit crui::state speed{0 * km / h};

void reset() { speed = 0 * km / h; }

constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {320 * px, 240 * px}},
  crui::label({.text = "Speed"}),
  crui::arc(
    {
      .range = {0, 240},
      .size  = {120 * px, 120 * px},
      .value = crui::bind(speed),
    },
    crui::label({.align = "center", .text = crui::bind(speed)})
  ),
  crui::button({.on_clicked = &reset}, crui::label({.text = "Reset"}))
);
```

![The screen this code draws: the title Speed, a dial at half its range with "120 km/h" inside it, and a Reset button](docs/media/quick-start.png)

The dial and its label follow `speed`, and the button's handler `reset` sets it. This is the [quick start](docs/quick-start.md): a test runs it and compares its picture with the one above, byte for byte.

## A watch on a round display

<!-- number: count.watch_screens -->24<!-- /number --> screens, turned by a bezel and moved by a finger, on a round face of 466 px: a launcher, a map, notifications, a timer and more. Its pages are the same on a desk and on the board, and [the watch's page](docs/watch.md) walks through the code. The pictures above are drawn by its test.

**Try it on your desk.** You need GCC 16.2 or newer (`g++-16`), CMake 3.30 or newer, Ninja and SDL2. The mouse is the finger and the wheel is the bezel.

```sh
git clone https://github.com/CppReflectUI/CppReflectUI && cd CppReflectUI
cmake -DCPPREFLECTUI_BUILD_WINDOW_EXAMPLES=ON --preset host-v96
cmake --build --preset host-v96 --target watch_window
./build/host-v96/examples/watch/watch_window
```

**Build it on this board:** the [Waveshare ESP32-S3-Touch-AMOLED-1.75](https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-1.75). You need ESP-IDF at commit `5b795ce66ff460733a2b44a0c0dae1172a8222a3`, which brings GCC 16.2 for the chip ([how to install it](docs/watch.md#build-it-on-this-board)). With the board on USB:

```sh
. "$IDF_PATH/export.sh"
idf.py -C ports/esp32s3_amoled_175/watch -B build/esp32s3-watch build flash monitor
```

The time and notifications come from a paired iPhone, weather and map need Wi-Fi and the board's -G version with a satellite receiver: [what needs what](docs/watch.md#build-it-on-this-board). Questions about the board are welcome in [an issue](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=feedback.yml).

## Why CppReflectUI

- **Mistakes are compile errors that say how to fix them.** A width without a unit, a misspelled LVGL value, an id that does not exist: each stops the build with a message. More than <!-- number: compile_fail.more_than -->550<!-- /number --> [compile-fail tests](tests/fail) pin those messages.
- **A screen takes no heap of CppReflectUI's own.** The compiler builds the tree and sizes what it keeps. Styles, looks and constant texts stay in read-only memory. Bindings and tasks take their memory from LVGL's own pool, measured every night on a Cortex-M4 ([Targets](docs/targets.md)). The setting `"allow": {"allocation": false}` stops the build at each part that would use the system heap ([Settings](docs/settings.md)).
- **Made for AI agents as much as for people.** A [Claude Code skill](skills/write-ui/SKILL.md) tells an agent how to write a screen. A program can serve its screen to an agent over MCP: a [tree dump, screenshots and patches by id](examples/agent/mcp_host.cpp).

Compile time is measured per feature, every night: [the compile cost](docs/research/compile-time.md). Each check of the compiler, of the tests and of the device builds, with its file and its CI job: [What is checked, and where](docs/evidence.md).

## Build a coffee machine in seven steps

![The finished coffee machine: the title CHOOSE A DRINK, the step dots and a gear, four tiles with a photo, a name and a price, the espresso tile filled black with a tick, and the button NEXT](docs/media/coffee-7.png)

[Build a coffee machine in seven steps](docs/tutorial.md). The tutorial grows the touch panel of a coffee machine from one screen into a whole program: typed values, pages and swipes, a brewing ring with a hold that cancels, Signal's colours by reference with a day and a dark mode, icons, files by screen, and a service page. Each step is a program in [examples/coffee](examples/coffee) that a test builds, drives with a finger and compares with the picture on the page, byte for byte, as it does for the picture above.

## State and bindings

A state holds a typed value of the application. Widgets follow it, and so do values computed from it.

<!-- snippet: examples/state/main.cpp tree -->
```cpp
constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {320 * px, 240 * px}},
  crui::dropdown({
    .ext_click_area = 6,  // a finger may press beside the box
    .options        = crui::options_of<drink>,
    .selected       = crui::bind(chosen),
    .size           = {140 * px, 36 * px},
  }),
  stepper<cups>(cups_text),
  crui::slider({
    .ext_click_area = 20,  // a finger may press beside the thin bar
    .range          = {1, 5},
    .value          = crui::bind(bold),
    .width          = 200 * px,
  }),                                                        // follows, and writes back
  crui::label({.text = crui::bind(dose)}),                   // a quantity shows its unit: "18 g"
  crui::label({.text = crui::bind(needed, "{} g in all")}),  // a format shows the number only
  crui::label({.hidden = crui::bind(enough), .text = "Not enough beans"})
);
```

`chosen`, `cups` and `bold` are states. `dose`, `needed` and `enough` are `crui::computed` values made from them. The dropdown and the slider write the user's choice back. A state of a plain `int` stops the build, because the number does not say what it is.

[State and bindings](docs/state.md) has the rest.

## A list

A list holds rows of a struct, and shows a row template for each. A change touches the widgets of its own row only.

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

`crui::each(tracks, &track::id, {.selected = crui::bind(current)}, track_row)` shows the rows. The list holds its rows inside itself, with room for eight. `tracks.update(row, [](track& t) { ++t.plays; })` sets the labels of that one row again.

[Lists](docs/lists.md) has the rest.

## A look from design tokens

An element names its look, and the token file says how it looks.

<!-- snippet: examples/looks/screen.hpp tree -->
```cpp
constexpr auto tile = []<action Action> {
  return crui::button(
    {.style = crui::look<"tile"> | crui::look_of<"tile", Action>},
    crui::label({.text = crui::like<Action, names>})
  );
};

constexpr auto ui = crui::group(
  {.style = crui::look<"page">}, crui::label({.text = "Printer", .style = crui::look<"title">}),
  crui::group(
    {.style = crui::look<"tiles">}, crui::for_each<action, crui::but<action::none>>(tile)
  ),
  crui::label({
    .checked = true,
    .text    = "Ready to print",
    .style   = crui::look<"status">,
  })
);
```

![The screen of the looks example: a title, three tiles Print, Scan and Copy, and a status line](docs/media/looks.png)

`crui::look<"tile">` builds a constant style from the group `tile` of [tokens.json](examples/looks/tokens.json). The compiler checks each entry against the style property of its name. The token file stays plain Design Tokens Format 2025.10, which design tools open.

A project's token file may name another file's tokens instead of copying them: `crui::tokens_over<tokens_json, crui::signal::day_document>` reads it over Signal's colours. [Looks](docs/looks.md) and [Design tokens](docs/tokens.md) have the rest.

## A task

A task is a coroutine on LVGL's loop. It waits for events, time and animations, in the order they happen.

<!-- snippet: examples/bounce/scene.hpp bounce -->
```cpp
inline crui::task<> bounce(crui::view<"obj"> box_view) {
  for (bool to_right = true;; to_right = !to_right) {
    crui::spawn(slide(box_view, to_right ? left : right, to_right ? right : left), box_view);
    co_await fall(box_view, drop_height);
    for (int height = next_height(drop_height); height > last_height;
         height     = next_height(height)) {
      co_await rise(box_view, height);
      co_await fall(box_view, height);
    }
    co_await crui::sleep(rest);
    co_await rise(box_view, drop_height);  // picked up again
    co_await crui::sleep(held);
  }
}
```

A ball falls, bounces lower each time, rests and is picked up again. `crui::spawn(task, owner)` ties a task to a widget, and the task ends when the widget is deleted.

A display can follow a state: `display.follow(mode, {crui::signal::day, crui::signal::dark})` makes the theme of the state's value the display's theme, and setting the state restyles every widget in place ([Themes](docs/themes.md)). `.look = crui::mode_look<"tile">` takes the same group of two token files, one for each mode, and its styles follow the state too ([Looks](docs/looks.md)) `crui::animate` moves a widget's properties and its local style values, such as `.opa` and `.translate_y`; `crui::in<"knob", "pressed">(view)` names the part and the state of a style value. [Tasks](docs/tasks.md) and [Animation](docs/animation.md) have the rest.

## A design system: Signal

Signal comes with CppReflectUI: design tokens, themes and typefaces. Its theme styles every widget, so a screen needs no colour of its own.

<!-- snippet: examples/signal_type/main.cpp readme -->
```cpp
// A copy: a reference to the tokens would keep the token file in the program.
constexpr auto text = crui::signal::type_tokens.text;

constexpr auto title = crui::signal::type(text.title);  // 24 px, the space to the tilde
constexpr auto reading =
  crui::signal::numerals(text.numeral_l);  // 72 px, the sixteen characters of a reading

constexpr auto ui = crui::column(
  {
    .flex_align = {"center", "center", "center"},
    .size       = {320 * px, 240 * px},
    .style      = {.pad_gap = crui::signal::dark_tokens.space._2},
  },
  crui::label(
    {.text = "LIVING ROOM", .style = crui::style({.text_font = title}) | text.title}
  ),  // and its spacing
  crui::label({
    .text  = "21.5°",
    .style = {.text_font = reading},
  }),
  crui::label({.text = "Heating to 22 degrees."}), crui::button(crui::label({.text = "HOLD"}))
);
```

![The screen in Signal: the title LIVING ROOM, the reading 21.5 degrees in large condensed digits, a line of text and a lime button that says HOLD](docs/media/theme-signal-type.png)

The program names the theme once, `crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark_with_type>`, and the display takes it. The compiler draws the two fonts from Signal's TrueType files into read-only memory. A program of many files links them once, through the library `cppreflectui::signal_type`.

[Themes](docs/themes.md) has the rest, and how to make a theme of your own.

## A project split into files

The printer port keeps each page in a file of its own. The shell declares them:

<!-- snippet: examples/ports/slint/printer/pages.hpp pages -->
```cpp
// The pages, each defined in its own file as crui::page_of<ui>: the shell shows them with
// crui::shown, and none of their trees is compiled in the shell.
extern const crui::page home_page;
extern const crui::page settings_page;
extern const crui::page ink_page;
extern const crui::page print_page;
extern const crui::page scan_page;
extern const crui::page copy_page;
extern const crui::page usb_page;
```

A page's file ends with `constinit const crui::page home_page = crui::page_of<ui>;`. The shell shows the page of a state with `crui::shown(active_page, crui::is<page::home>(home_page), ...)`. Every value has an arm, and nobody writes a size.

[Pages that follow a state](docs/mounting.md#pages-that-follow-a-state) and the [printer walkthrough](docs/port-slint-printer.md) have the rest.

## More

- [The documentation](docs/README.md): every feature has a page, from the tree and its widgets to fonts, images, input and settings.
- [What works today](https://cppreflectui.github.io/#features), and the [status page](https://cppreflectui.github.io/status.html) with what is planned.
- Coming from [Qt Quick](docs/from-qt.md), [Slint](docs/from-slint.md) or [TouchGFX](docs/from-touchgfx.md); the [examples](examples/README.md) hold the ports.

## Requirements

- GCC 16.2 or newer (`-std=c++26 -freflection`).
- CMake 3.30 or newer, and Ninja.
- No precompiled header that holds CppReflectUI's headers. With GCC 16.2 a precompiled header silently drops the precondition checks of templates ([GCC bug 128909](https://gcc.gnu.org/bugzilla/show_bug.cgi?id=128909)).

## Build and test

```sh
cmake --preset host-v96 && cmake --build --preset host-v96 && ctest --preset host-v96
```

`host-v96` builds against LVGL v9.6.1, and `host-v10` against the v10 development line (commit `d403cb90`). `-DFETCHCONTENT_SOURCE_DIR_LVGL=<path>` builds against a local checkout of LVGL.

## On a microcontroller

One UI framework, from a low-cost microcontroller up. The library builds with `-fno-exceptions -fno-rtti`. A slice of it runs on an Arm Cortex-M4 in QEMU every night, and the watch example runs on an ESP32-S3 board with a round touch display. [Targets](docs/targets.md) says how to build it, and what it costs.

## With Claude Code

The repository is also a Claude Code plugin. Its skill `write-ui` tells an agent which page to read for each feature, which header a name needs, and what to do with an error. Its research notes give an agent what is known about LVGL, C++26 and device UIs, with sources.

```text
/plugin marketplace add CppReflectUI/CppReflectUI
/plugin install cppreflectui@cppreflectui
```

## In your editor

clangd cannot parse reflection, so CppReflectUI gives it stub headers of the public API. Add `cppreflectui_editor_support()` to your `CMakeLists.txt`, and your editor completes the members of `crui::arc({.` and marks a wrong name. [Editor support](docs/editor-support.md) says what works.

## Website

The site, <https://cppreflectui.github.io/>, is the plain HTML and CSS in `site/`, published on every push to `main`. `cd site && python3 -m http.server` previews it, and `python3 tools/check_site.py` checks every link. Update `site/status.html` with every feature.

## Feedback

CppReflectUI 0.2.0 is a public preview. Tell us what you built, what worked, and what got in your way: [open a feedback issue](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=feedback.yml), or [report a bug](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=bug.yml) with the smallest code that shows it. Your feedback decides what comes next.

## Licence

MIT, as is LVGL: no royalty per device, and no licence per developer seat. [NOTICE.md](NOTICE.md) lists the borrowed parts and their licences.

CppReflectUI was called lvgl26 until version 0.2.0. It builds on LVGL and is an independent project, not affiliated with or endorsed by LVGL.
