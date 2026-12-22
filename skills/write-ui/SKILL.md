---
name: write-ui
description: Use when writing or changing application code that uses CppReflectUI: a screen, a widget tree, a style, a theme, a list, a font, a picture, a task, input, or a program's main. Also use when a CppReflectUI build fails, for example with "is not a member of 'crui'" or "needs #include". Points to the page for each feature and to the rules that the compiler and the build enforce.
version: 0.1.0
---

# Writing a user interface with CppReflectUI

CppReflectUI is a C++26 framework over LVGL, in namespace `crui`.
The pages under [docs/](../../docs/README.md) are the source; this skill holds no copy of them.
Read the page of a feature before writing code that uses it.

## Start here

1. Read [docs/quick-start.md](../../docs/quick-start.md): a state, a tree, a mount and a `main`, in one file that the tests build.
2. Copy its shape: [examples/quick_start/main.cpp](../../examples/quick_start/main.cpp) and its [CMakeLists.txt](../../examples/quick_start/CMakeLists.txt).
3. Read [docs/rules.md](../../docs/rules.md), "Writing good CppReflectUI code": the rules every page teaches, each with an id. Follow them, and cite the id when a review or a commit applies one.
4. For a feature beyond it, open that feature's page from the list below.

The compiler is GCC 16.2 or newer, with `-std=c++26 -freflection`. No other compiler builds the code.

## Which header

`<crui/crui.hpp>` is the core. A feature that costs compile time has a header of its own, and `<crui/all.hpp>` holds them all.
[docs/which-header.md](../../docs/which-header.md) lists every name with its header, and the error texts that mean a header is missing.

- Include `<crui/crui.hpp>` and the header of each feature the file uses. Use `<crui/all.hpp>` only for a first program.
- When the build prints `main.cpp:12: crui::list needs #include <crui/list.hpp>`, or the compiler `crui::list is in <crui/list.hpp>: add #include <crui/list.hpp>`, add that include. Do not look for another cause.
- When GCC says `'list' is not a member of 'crui'`, look the name up on that page.

## The page for each feature

| To write | Read |
|---|---|
| A screen as one tree, its properties and their order | [docs/tree.md](../../docs/tree.md) |
| Values that widgets follow, values made from them, an action that follows them | [docs/state.md](../../docs/state.md) |
| A widget of a tree by its id, and who owns a widget | [docs/views.md](../../docs/views.md) |
| Units, angles, and LVGL's values by name | [docs/values.md](../../docs/values.md) |
| Mounting a tree, pages that follow a state, one of several trees in a slot | [docs/mounting.md](../../docs/mounting.md) |
| A choice by value that covers every case | [docs/match.md](../../docs/match.md) |
| A sequence of steps over time, work from another thread | [docs/tasks.md](../../docs/tasks.md) |
| A property that moves | [docs/animation.md](../../docs/animation.md) |
| Design tokens, and styles that take them | [docs/tokens.md](../../docs/tokens.md) |
| A look for all widgets of a kind | [docs/themes.md](../../docs/themes.md) |
| A look named by the design, from the token file | [docs/looks.md](../../docs/looks.md) |
| Rows that change | [docs/lists.md](../../docs/lists.md) |
| The same part many times | [docs/repetition.md](../../docs/repetition.md) |
| A choice among options, from an enum | [docs/options.md](../../docs/options.md) |
| Fonts | [docs/fonts.md](../../docs/fonts.md) |
| Pictures | [docs/images.md](../../docs/images.md) |
| The program's `main`: the application, its clock, a display and its panel | [docs/application.md](../../docs/application.md) |
| A pointer, the loop of a program, a window | [docs/input.md](../../docs/input.md) |
| A microcontroller, and what a program costs there | [docs/targets.md](../../docs/targets.md) |
| A function that returns a piece of tree | [docs/concepts.md](../../docs/concepts.md) |
| What the program may use, and the library's strictness | [docs/settings.md](../../docs/settings.md), and the skill `settings` |
| Completion and errors in the editor | [docs/editor-support.md](../../docs/editor-support.md) |
| Code that comes from Qt, Slint or TouchGFX | [docs/from-qt.md](../../docs/from-qt.md), [docs/from-slint.md](../../docs/from-slint.md), [docs/from-touchgfx.md](../../docs/from-touchgfx.md) |

Every widget, property, enumerator and style member is in [docs/reference/](../../docs/reference/), as data that the library prints about itself.
Look a name up there; do not guess it from LVGL's C names.

## Rules the code must follow

- A program starts LVGL with `crui::application` and gets its screen from a `crui::display`. It calls no `lv_init`, `lv_display_*`, `lv_tick_*` or `lv_timer_handler`.
- Application code names no `lv_` function, `lv_..._t` type or `LV_` name. `raw()` is the one door to the C API, for what CppReflectUI has no form for.
- An LVGL enumerator is a name in quotes: `.align = "center"`.
- A tree and a `view.set` call the setters in the order of the properties, except for the few that LVGL needs in another (the map of a button matrix first, its controls and the cursor of a text area last): [detail/setter_order.hpp](../../include/crui/detail/setter_order.hpp) lists them. Write the properties in the order of the group rule below; nothing else is needed.
- Properties go in four groups, each alphabetical: the `id`, the properties (`size`, `text`, ...), the styles (`style`, `style_pressed`), the handlers (`on_clicked`). A list out of order is a compile error that names one field; `python3 tools/order_properties.py <files>` puts the properties of existing code in order.
- Children are arguments of the call: `crui::group({...}, child, child)`. Build a screen from named pieces (small constants, each at most about three levels deep) that the screen lists. A comma after the last property puts one property on each line. Then run `python3 tools/format_ui.py <files>` (clang-format 21 to 23): it lays the tree out, and a check fails on a file it would change. `python3 tools/call_form.py <files>` turns `[...]` children into arguments.
- A project of several files draws each font once, in a file of its own: `font_<token>.cpp` defines `crui::font_object<"text.title">` with `crui::draw<"text.title">(type)`, and every other file writes `.text_font = crui::font_of<"text.title">`. A one-file program keeps `type(token)`. The build names a missing file; see [docs/fonts.md](../../docs/fonts.md).
- A style takes design tokens. Add a missing token to the project's token file; `crui::raw(...)` marks a reasoned exception.
- A measure is a quantity with a unit (`120 * px`, `120 * km / h`), a count is `crui::counter`, anything else a named type. A plain integer in a state is refused.
- Only `crui::mount` and `crui::owned` own widgets. A view never deletes one.
- Work that goes on while a part of the screen exists is started with `crui::spawn(task, owner)`: it ends when the owner is deleted.
- No macros and no `#if` for settings: the settings file decides.
- Do not put CppReflectUI's headers into a precompiled header. GCC 16.2 then silently drops precondition checks.

## When the build fails

CppReflectUI turns a mistake into a compile error whose message says how to fix it.

1. Read the first error, and the `note:` lines under it: the message is often there.
2. Do what it says before trying another approach. A message that names a settings key, a token, a header or a property is exact.
3. A property or enumerator that "does not exist" is usually a C name: find the CppReflectUI name in the reference data.
4. If a message is the compiler's own and names no fix, check [docs/which-header.md](../../docs/which-header.md) first, then the page of the feature.

## Checking the work

- Build and run the program's tests; a tree that compiles is already checked against the widgets' properties.
- For a picture of the screen, write one with `crui::write_png` from `<crui/png.hpp>`, as the quick start does.
- A change of syntax or of a feature in this repository also updates `README.md` and `site/index.html`; `python3 tools/check_readme.py` holds the README to the code.

## What not to do

- Never copy LVGL C examples into application code: port them, as [docs/port-lvgl-examples.md](../../docs/port-lvgl-examples.md) shows.
- Never silence a CppReflectUI error with a cast or with `raw()`.
- Never invent a property, an enumerator or a token: the reference data and the token file list them all.

## When a swipe, a tap or a place on the screen is wrong

Reproduce it before explaining it: [CLAUDE.md](../../CLAUDE.md), "A bug the user sees or touches".

- Drive the pointer in the program's own test and end with a capture of the screen, as `a_swipe_back_during_a_slide` in [examples/watch/scenarios/face.cpp](../../examples/watch/scenarios/face.cpp) does.
- On a board, [tools/board_screen.py](../../tools/board_screen.py) moves a finger and takes a picture over the console.
- A widget whose children can lie outside it, even while they slide, scrolls under a finger and takes the swipe: give it `.scroll_dir = "none"`. The holder of `crui::shown` does that itself.
