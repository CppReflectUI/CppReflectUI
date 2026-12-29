# Large enough for a finger

The compiler checks that everything a finger presses is large enough to hit. A button that is too low stops the build, and the message says how low it is and what to write.

Header: `<crui/crui.hpp>`, the core.

## The smallest example

There is nothing to write. This screen does not compile:

<!-- snippet: tests/fail/touch_low.cpp -->
```cpp
// A key that a finger misses.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::button({.size = {96 * px, 40 * px}}, crui::label({.text = "Save"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
```

<!-- message: touch_low -->
```text
error: static assertion failed: crui: the button 'Save' is too small for a finger: its height is 40 px. What a finger presses is at least 48 by 48 px (crui::touch_target). Give it a larger .size, or let the finger press around it: .ext_click_area = 4. If it must stay so, say why: .style = ... | crui::touch_unchecked<"sixteen keys share a small face">.
```

## How it works

Where a tree is mounted, the compiler walks it once and works out the least width and height of each widget that takes a press. It reads what LVGL will read: the size that LVGL gives the kind of widget, the theme, the `.look`, the `.style`, and the widget's own properties. Both must be at least 48 px. That is the 48 dp of Material Design; WCAG 2.2 asks for at least 24 px ([2.5.8](https://www.w3.org/WAI/WCAG22/Understanding/target-size-minimum.html)).

- **What takes a press** is a button, a slider, a switch, a checkbox, a dropdown, a roller, a text area, a spinbox, an arc and an image button, and any other widget with `.checkable` or with a handler of a press, such as `.on_clicked`. `.clickable = false` takes a widget out: an arc that only shows a number is one.
- **A box inside it hands the press on.** A `crui::group`, `crui::row` or `crui::column` inside a widget that takes a press is not clickable, so a finger on the text of a card presses the card. The box keeps the press when it says so: an `.id`, a handler, `.clickable` or a scroll property.
- **The area around a widget counts.** `.ext_click_area = 20` lets a finger press 20 px beside a widget on each side, and the widget looks as before. LVGL gives a slider and an arc a little of it.
- **What the compiler cannot tell is an error too**, until the code says the size: a widget as large as its text, a part of the screen, what a row has left over, a size that follows a state.
- **It costs the program nothing.** The check is gone when the compiler is done.

LVGL's own switch is 30 px high and its slider 13 px, so each needs a word: a size, or an `.ext_click_area`. A button of [Signal](themes.md) is 48 px high and wide, so it needs none.

## Say the size

A size in pixels says it all: `.size = {96 * px, 48 * px}`. For a widget that is as large as its text, or takes what a row has left, say the least size in its look, its style or the theme, and the layout stays free: `min_width` and `min_height`. A row that puts its children in the middle needs the height itself: LVGL puts them at the top of a row that is as high as its content, also when `min_height` makes it higher. This is a thin slider that a finger still hits:

<!-- snippet: examples/follow/main.cpp follow -->
```cpp
// How far along the track the dot is, in percent: the slider writes it.
constinit crui::state along{crui::percent{25}};

constexpr int track = 240;  // px, the way the dot can go
constexpr int dot   = 24;   // px across

// Where the dot stands, and how well it is seen: the further, the fainter.
constinit crui::computed dot_x{
  [](crui::percent p) { return p.value * (track - dot) / 100 * px; }, along
};
constinit crui::computed dot_seen{
  [](crui::percent p) { return crui::percent{100 - p.value / 2}; }, along
};

constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {320 * px, 160 * px}},
  crui::group(
    {.size = {track * px, dot * px}},
    crui::group({
      .id    = "dot",
      .size  = {dot * px, dot * px},
      .x     = crui::bind(dot_x),  // a position follows a state of a length
      .style = crui::style({
        .bg_color = sig.color.active,
        .bg_opa   = crui::raw(crui::opa::cover),
        .opa      = crui::bind(dot_seen),  // a value of the widget's own style follows a state too
        .radius   = sig.space._3,
      }),
    })
  ),
  crui::slider({
    .ext_click_area = 20,  // a finger may press beside the thin bar
    .range          = {0, 100},
    .value          = crui::bind(along),
    .width          = track * px,
  })
);
```

## Name the size for your panel

The compiler counts pixels and does not know how large they are on your panel. A fingertip needs about 9 mm. On a dense panel that is more than 48 px, so the program says the number once, in the header that every file with a tree includes. The watch has 466 px on 1.75 inches, and 9 mm are 94 px:

<!-- snippet: examples/watch/design/design.hpp touch -->
```cpp
// What a finger presses is 9 mm on the watch's panel: the compiler checks each control against it.
template <>
inline constexpr auto crui::touch_target<crui::override> = watch::tok.size.target;

namespace watch {
// The keys of the calculator and of the password are smaller: size.key, 6.7 mm.
inline constexpr auto small_key =
  crui::touch_unchecked<"sixteen keys and a result share the round face">;
}  // namespace watch
```

A file that does not include that header is checked with 48 px, and nothing says so.

## Say why a widget is small

`crui::touch_unchecked<"why">` says that a widget is small on purpose, for itself and for the widgets in it. The reason stays in the code for the next reader. An empty reason does not compile. The keys of the watch's calculator are 70 px, 6.7 mm on its panel, because sixteen of them and the result must fit a round face: they carry `small_key` from the code above, joined to their look with `|`.

It holds in every state, so it stands beside `crui::on`, not in it, and a theme cannot hold it.

## What the compiler checks

A button that is as large as its text:

<!-- snippet: tests/fail/touch_content.cpp -->
```cpp
// A button as large as its text.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::button(crui::label({.text = "Save"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
```

<!-- message: touch_content -->
```text
error: static assertion failed: crui: the compiler cannot tell whether the button 'Save' is large enough for a finger: its width and its height depend on what it holds. What a finger presses is at least 48 by 48 px (crui::touch_target). Say its size, .size = {96 * crui::px, 48 * crui::px}, or the least one: .min_width and .min_height in its style, its look or its theme. If it must stay so, say why: .style = ... | crui::touch_unchecked<"sixteen keys share a small face">.
```

A box that takes a press through a handler:

<!-- snippet: tests/fail/touch_handler.cpp -->
```cpp
// A box takes a press when it has a handler of one.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::group(crui::box({.id = "key", .size = {30 * px, 36 * px}, .on_clicked = [] {}}));

void build(crui::obj screen) { crui::place<ui>(screen); }
```

<!-- message: touch_handler -->
```text
error: static assertion failed: crui: the obj 'key' is too small for a finger: its width is 30 px and its height is 36 px. What a finger presses is at least 48 by 48 px (crui::touch_target). Give it a larger .size, or let the finger press around it: .ext_click_area = 9. If it must stay so, say why: .style = ... | crui::touch_unchecked<"sixteen keys share a small face">.
```

The other mistakes are the tests `touch_*` of `tests/fail/`: an `.ext_click_area` that is not enough, a size that follows a state, what a row has left, a part of the screen or of a parent, a limit that is not known, a statement in a theme or in `crui::on`, and a `crui::touch_target` that is no number of pixels.

## What it does not check

The check reads a constant tree. It says nothing about these, and gives no message for them:

- The parts of a widget that are pressed one by one: the keys of a keyboard and a button matrix, the days of a calendar, the cells of a table, the tabs of a tab view, the entries of a list, the rows of a roller and of an open dropdown.
- Whether the finger can reach the area: LVGL gives a press to a child only inside its parent, another widget may lie over it, and two areas made with `.ext_click_area` may overlap.
- The space between two widgets that a finger presses.
- A size that a style sets for one state only, such as a smaller button while it is pressed, and `transform_scale`.
- A cell of a grid that stretches its widget: the compiler takes the widget's own size.
- What the program changes later: `view.set({...})`, a widget made at run time, a document of `crui::runtime`, a handler added to a widget that has none in the tree, a task that waits for `clicked`, and everything done through `raw()`.
- A tree mounted in a widget that is no screen, and a page of another file: a size of 100 percent counts as the whole screen.
- The panel: how many millimetres a pixel is.

## Turn it off

A program without a touch panel, turned by a knob or by keys, sets the key `rules.small_touch_targets` of the [settings file](settings.md) to `true`:

```json
{"rules": {"small_touch_targets": true}}
```

## What it costs

At run time nothing. At compile time the walk is part of every file that mounts a tree; [the research note](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/app-rules.md#what-touch-size-costs) has the measurements.

## Rules

<!-- rules: checked-12 checked-13 -->
- [`checked-12`](rules.md#checked-12): Give everything a finger presses a size, or a least size in its look: `.size`, `min_width` and `min_height`.
- [`checked-13`](rules.md#checked-13): Let the finger press around a thin widget with `.ext_click_area`; use `crui::touch_unchecked` only when there is no room.
<!-- rules: end -->

## Names

`crui::touch_target` and `crui::touch_unchecked`, both in the core.
