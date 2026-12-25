# Text that can be read

The compiler checks that every text of a screen can be read on what it lies on. A label that is too faint for its button stops the build, and the message names both colours.

Header: `<crui/crui.hpp>`, the core. The examples below also use `<crui/look.hpp>`, `<crui/png.hpp>`, `<crui/shown.hpp>` and `<crui/icons.hpp>`.

## The smallest example

There is nothing to write. This screen does not compile:

<!-- snippet: tests/fail/contrast_low.cpp -->
```cpp
// A text that is too faint for its ground.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr auto ui = crui::group({.style = {.bg_color = crui::raw(crui::rgb(0xffffff)), .bg_opa = crui::raw(100 * crui::pct)}},
  crui::label({.text = "Save", .style = {.text_color = crui::raw(crui::rgb(0x888888))}}));

void build(crui::obj screen) { crui::place<ui>(screen); }
```

<!-- message: contrast_low -->
```text
error: static assertion failed: crui: the label 'Save' cannot be read: #888888 on #ffffff is a contrast of 3.5, and text needs 4.5 (WCAG 2.2). Give the label another text_color or bg_color.
```

## How it works

Where a tree is mounted, the compiler walks it once with the colours that LVGL will use: the theme, then the `.look`, then the `.style` of each widget. It carries the ground and the text colour down the tree, and compares the two wherever LVGL draws text. The limits are those of WCAG 2.2: 4.5 to 1 for a text of any size ([1.4.3](https://www.w3.org/WAI/WCAG22/Understanding/contrast-minimum.html)), and 3 to 1 for an icon ([1.4.11](https://www.w3.org/WAI/WCAG22/Understanding/non-text-contrast.html)).

- **Every state counts.** A label in a button is checked at rest, and again for each state that a style of the button or its theme names: pressed, checked, focused, and pressed while checked. A disabled widget is not checked, as in WCAG.
- **A half-transparent ground** is mixed with what lies under it, as LVGL mixes it.
- **What the compiler cannot tell is an error too**, until the code says what the text lies on: a picture, a gradient of several colours, a colour that follows a state, a widget that may lie under the text, the indicator of a slider or a bar that holds the text.
- **It costs the program nothing.** The check is gone when the compiler is done, but for one comparison of the display's theme when a tree is mounted.

## Name the theme

A program with LVGL's own look names no theme. `crui::display` starts that look with a darker blue than LVGL's, `#1565c0`, because white on LVGL's `#2196f3` is a contrast of 3.1.

A program with a theme names it once, in the header that every file with a tree includes. The display takes it from there:

<!-- snippet: examples/watch/design/design.hpp look -->
```cpp
// The look of the display: the compiler checks with it that every text can be read.
template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark>;
```

A display that follows a mode names the theme of each, and every tree is checked in all of them:

<!-- snippet: examples/theme_follow/main.cpp themes -->
```cpp
// The looks that the display changes between: the compiler checks with each that every text can be read.
template <>
inline constexpr auto crui::display_themes<crui::override> =
  crui::themes_of<crui::signal::day, crui::signal::dark>;
```

A tree that is mounted on a display with a theme the program did not name breaks a contract of `crui::mount`, and the program stops: its text was checked on other colours. This also finds a file that forgot to include the header with the declaration.

## Say what the compiler cannot see

`crui::text_ground(colour)` says what the text of a widget, and of the widgets in it, lies on. Nothing is drawn. The compiler then checks the text against that colour. This is the credit of the watch's map, which lies on the rim around the map:

<!-- snippet: examples/watch/screens/map.cpp credit -->
```cpp
  crui::widget<"arclabel">({
    .alt                   = crui::bind(kept.map_dark),
    .angle_size            = credit_size,
    .angle_start           = credit_from,
    .dir                   = "counter_clockwise",
    .radius                = tok.size.map_credit_radius->raw(),
    .text                  = "© OpenStreetMap",
    .text_horizontal_align = "center",
    .style = crui::look<"map-credit"> | caption_text | crui::text_ground(tok.color.map_ground) |
             crui::on("alt", crui::text_ground(tok.color.map_ground_dark)),
  }),
```

Give it two colours for a ground that changes, the darkest and the lightest: `crui::text_ground(tok.color.night, tok.color.dusk)`. The text must then be readable on both and on all between them.

`crui::contrast_unchecked<"why">` says that nothing can be said, and why. The text is not checked, and the reason stays in the code for the next reader. An empty reason does not compile.

Both are parts of a style, joined with `|`, and a theme cannot hold them. They hold in every state, so they stand beside `crui::on`, not in it, with one exception: the ground of one state. A look that changes with a state, such as the dark form of the watch's map (`.alt`), has another ground there, and a `crui::text_ground` alone in the `crui::on` of that state says it. The last one that holds in a state wins, as any style does, and a part of a widget has none of its own:

<!-- snippet: examples/watch/screens/map.cpp aim -->
```cpp
  crui::label({
    .alt    = crui::bind(kept.map_dark),
    .hidden = crui::bind(aim_is_hidden),
    .text   = crui::glyph<"plus">,
    .style  = crui::look<"map-aim"> | control_icons | crui::text_ground(tok.color.map_ground) |
             crui::on("alt", crui::text_ground(tok.color.map_ground_dark)),
  }),
```

## What the compiler checks

A text over a picture:

<!-- snippet: tests/fail/contrast_picture.cpp -->
```cpp
// A text over a picture.
#include <crui/crui.hpp>
#include <crui/png.hpp>

using namespace crui::units;

constexpr auto ui = crui::group(crui::image({.src = "A:photo.png"}), crui::label({.align = "center", .text = "Berlin"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
```

<!-- message: contrast_picture -->
```text
error: static assertion failed: crui: the compiler cannot tell whether the label 'Berlin' can be read: a picture may lie under it. Say what the text lies on: .style = ... | crui::text_ground(tok.color.scrim), or its darkest and lightest colour: crui::text_ground(tok.color.night, tok.color.dusk). If nothing can be said, say why: crui::contrast_unchecked<"the user picks the photo">.
```

A page of another file is checked in its own file, on the ground of the screen. So the `crui::shown` that shows it must stand on that ground:

<!-- snippet: tests/fail/contrast_page.cpp -->
```cpp
// A page of another file on a ground that its own file does not know.
#include <crui/crui.hpp>
#include <crui/shown.hpp>

using namespace crui::units;

enum class page { home, about };
constinit crui::state<page> current{page::home};
extern const crui::page home_page;

constexpr auto ui = crui::group({.style = {.bg_color = crui::raw(crui::rgb(0x000000)), .bg_opa = crui::raw(100 * crui::pct)}},
  crui::shown(current, crui::is<page::home>(home_page), crui::otherwise()));

void build(crui::obj screen) { (void)crui::mount<ui>(screen); }
```

<!-- message: contrast_page -->
```text
error: static assertion failed: crui: a page of another file is checked in its own file, on the ground and with the text colour of the screen (#f5f5f5), and this crui::shown stands on something else. Leave the ground, the text colour and the opacity of the widgets around it as they are, and give each page its own. If each page draws its own ground, say so: .style = ... | crui::contrast_unchecked<"each page draws its ground">.
```

The other mistakes are the tests `contrast_*` of `tests/fail/`: a text that is too faint while its button is pressed, in one of two themes, or as a placeholder; an icon; a text over a sibling, the indicator of a slider, a gradient, a layer that fades, a tint; a colour that follows a state.

The parts that are checked are the text of a label, a label on an arc, a checkbox, a dropdown, a roller, a text area and a spinbox. For these the compiler also reads the selected row of the roller, the list that the dropdown opens and its arrow, the mark of the checkbox, the placeholder and the character under the cursor.

## What it does not check

The check reads a constant tree. It says nothing about these, and gives no message for them:

- What the program changes later: `view.set({...})`, a widget made at run time, a document of `crui::runtime`, and everything done through `raw()`.
- Text that LVGL draws in a table, a keyboard, a button matrix, a calendar, a chart, a scale, a message box, a tab view and a span group, and the marked text of a text area.
- The moments between two states: a transition of a style, and a colour that `crui::animate` moves.
- A tree mounted in a widget that is no screen, and a tree in a `crui::one_of`: both are checked on the ground of the screen.
- Text that runs out of its widget, over a neighbour.
- The ring of an arc, a line, a border or a shadow under a text.
- Whether a statement is true. `crui::text_ground` is believed.
- The panel: glare, brightness, and a colour format of 16 bits, which moves a contrast by up to about 0.3.

A [scenario](scenarios.md) that measures drawn pixels covers these.

## Turn it off

The key `rules.unreadable_text` of the [settings file](settings.md), set to `true`, turns the check off for the whole program, with the contract of `crui::mount`:

```json
{"rules": {"unreadable_text": true}}
```

## What it costs

At run time, one comparison for each mounted tree. At compile time the walk is part of every file that mounts a tree; [the research note](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/app-rules.md#what-it-costs) has the measurements.

## Rules

<!-- rules: checked-10 checked-11 -->
- [`checked-10`](rules.md#checked-10): Name the themes of the display once, in the header that every file with a tree includes.
- [`checked-11`](rules.md#checked-11): Say what a text lies on where the compiler cannot tell, with `crui::text_ground`; use `crui::contrast_unchecked` only when nothing can be said.
<!-- rules: end -->

## Names

`crui::text_ground`, `crui::contrast_unchecked`, `crui::themes_of` and `crui::display_themes`, all in the core.
