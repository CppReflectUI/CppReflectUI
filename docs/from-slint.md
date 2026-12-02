# Coming from Slint

You write `.slint` files and want the same kind of screen in C++.
This page maps what you know to what CppReflectUI has today.

Slint compiles its own language to code. In CppReflectUI the screen is C++ already: a `constexpr` tree that the C++ compiler checks.
The printer demo of Slint is ported as an example: `examples/ports/slint/printer`.

## Concepts

| Slint | CppReflectUI |
|---|---|
| `export component App inherits Window { ... }` | A `constexpr` tree: `crui::column({...}, children...)` |
| `VerticalLayout`, `HorizontalLayout` | `crui::column`, `crui::row` |
| `Rectangle` | `crui::box`, or `crui::group` for a box with no padding of its own |
| `Text { text: ...; }` | `crui::label({.text = ...})` |
| `Button { clicked => { ... } }` | `crui::button({.on_clicked = &handler})` |
| `in-out property <int> speed` | An `crui::state`. A measure has a unit in its type |
| `text: root.speed` | `.text = crui::bind(speed)` |
| `value <=> root.speed` (two-way) | `.value = crui::bind(speed)` on an arc or a slider: the widget follows the state and writes back |
| `property <bool> over: speed > limit` | An `crui::computed`, bound like a state |
| `callback clicked()` | A function pointer: `.on_clicked = &handler`, or a coroutine that waits for the event |
| `animate x { duration: 200ms; easing: ease-in; }` | `crui::animate(widget, {.x = {0 * px, 80 * px}}, 200 * ms, crui::ease::in_quad)` |
| `states [ ... ]` and `transitions` | `crui::shown` on a state, with `.enter` and `.leave` transitions and `.enter_back` and `.leave_back` for the way back; `crui::match` on a value; `crui::animate` for the rest |
| `Timer { interval: 1s; }` | `co_await crui::sleep(1 * sec)` in an `crui::task` |
| `@image-url("a.png")` | `crui::image_file<a_png>`, decoded by the compiler. A photo may stay a file: `crui::encoded_image` |
| `Palette`, a global `Theme` | A theme, `crui::theme({...})`, and a W3C Design Tokens file |
| A font in a `Text` | A `crui::typeface` that the compiler makes from a TrueType file |
| `for item in model` | `crui::each(tracks, &track::id, row)`, a row template, over an `crui::list`. See [Lists](lists.md) |
| `@tr("...")` | Not there yet |
| The Slint viewer and live preview | Screenshots: `crui::write_png`, and the agent tools |

## What you get that Slint does not give

- **One language.** There is no `.slint` compiler step and no generated code to read.
- **Units in the type.** A length is not a time, and a speed is not a length.
- **A small runtime.** The tree is built from constants, and a constant text stays in flash.
- **MIT licence.** CppReflectUI and LVGL carry no terms that depend on the device or the number of units.

## Things that are the same

- Properties are typed, and a binding keeps a property in step with a value.
- A component is a unit of reuse. In CppReflectUI it is a C++ function that returns a piece of tree.
- Colors, sizes and durations come from one place, so a design change touches one file.

## How to port, step by step

These steps are for a person or an agent.
The [walkthrough of the printer panel](port-slint-printer.md) follows them on a whole application.

1. **Inventory the source UI.** List the components, the properties and callbacks, the `for` models, the `states` and `animate` blocks, the `@tr` texts, the fonts, the images and the themes. Check each against the concept table above and the list of what is not there yet.
2. **Make the decisions below.** Do it before you write code. Translations, lists and themes change the shape of the port.
3. **Make the token file.** Copy the colors, sizes, radii, durations and easing curves of your global (the printer demo keeps them in `DemoPalette`) into a W3C Design Tokens file. Add each font as a type style. A style takes tokens only.
4. **Port page by page, one file for each page.** A page is one constant tree and one function that mounts it. Start with the page that needs the fewest other parts. A `component` becomes a C++ function that returns a piece of tree.
5. **Bind state.** A property that several places read becomes an `crui::state`. A property made from others becomes an `crui::computed`. Keep a page's own state in the page's file, and shared state in one header.
6. **Add behaviour.** A `clicked => { ... }` handler becomes a function, named as `.on_clicked = &handler`. A `Timer` becomes a coroutine that sleeps. An `animate` block or a transition becomes `crui::animate` in a task.
7. **Build and run.** Build a page as soon as it is written. Write each page as a PNG file with `crui::write_png`, so that you and an agent can look at the result without a display.
8. **Compare a screenshot.** Take a screenshot of the Slint app at the same size, and put it beside the port. Keep the port's picture as a reference, and let a test compare every page on each push, as `tests/ports_printer.cpp` does.
9. **Check the memory.** Mount each page on the target and read `app.heap()`. Compare it with the heap you can spare.
10. **Record the gaps.** Write down each thing you left out or changed, and why, as the port's README does under "What differs from the original". Do not hide a gap behind a workaround that has no name.

## Decisions you must make

| Decision | Options | Our advice |
|---|---|---|
| Reusable parts | C++ functions now, or wait for components with state and slots | Write functions, and pass the state in as an argument. A part that takes children takes them as `crui::tree_node auto` parameters ([Concepts](concepts.md)) |
| Lists | Fixed children, `crui::each` over an `crui::list`, or wait for a list that recycles its rows | `crui::each` for a list of up to a few dozen rows that changes. A long scrolling list that recycles its rows is a gap: decide before you start |
| Translations | One language, one build for each language, or a switch at run time | `@tr` has no counterpart. Keep the texts of a build in one header. A switch at run time is a gap |
| Fonts, sizes and glyphs | Compile-time fonts with `crui::typeface`, or `crui::scaled_font` for a size known at run time | List the sizes the design uses, and the characters it shows. Each size costs compile time and flash: see [Fonts](fonts.md). `crui::scaled_font` needs `CPPREFLECTUI_TTF` |
| Images | Compile-time pictures with `crui::image_file`, or files decoded on the device with `crui::encoded_image` | Icons and small art at compile time. Photos stay files, and a decoder is a CMake option: `CPPREFLECTUI_PNG` or `CPPREFLECTUI_JPEG`. Convert SVG to PNG at the size shown |
| Memory budget | Measure with `app.heap()` after each mount | Measure on the target, and keep headroom. `app.heap()` reads zero when LVGL uses another allocator. A label or a button takes about 200 bytes of heap on a Cortex-M4 |
| Page switching | Mount a page when shown and delete it when it goes, or mount all pages and hide them | `crui::shown(state, arms...)`: a page that is not shown has no widgets, and `.alive` keeps the pages shown last built and hidden. `.enter` and `.leave` animate the change, in the direction it goes. See [Where a tree lives](mounting.md#pages-that-follow-a-state). Slint's `if` does the same. `crui::one_of` does it for a root, in one memory. A page moved off screen keeps its widgets on the heap |
| Themes | One theme, or several that switch at run time | Several, if the design has them: `display.follow(mode, {day, dark})` restyles every widget in place when a state changes, and `.look = crui::mode_look<"tile">` gives a look a token file for each mode. See [Themes](themes.md#a-display-that-follows-a-state) and [Looks](looks.md#a-look-that-follows-the-mode). The printer port keeps one of Slint's four themes |
| Assets with an unclear licence | Use them, replace them, or leave them out | Replace them, and list each asset and its licence in a NOTICE file. A font's licence must allow its glyphs in a device |
| Something is missing | Change the design, leave it out, use `crui::raw(...)`, or wait | Look it up first. Then change the design, or leave it out and record it. Use `crui::raw(...)` for one reasoned exception |

Numbers for the memory row come from `docs/research/memory.md`.

## Not there yet

- **A `ListView` over a long model.** `crui::each` builds a row for each row of an `crui::list`, up to its capacity. A list that recycles its rows while it scrolls is planned. The printer port shows its queue with `crui::each`: a change of a job touches the widgets of that job only.
- **Components with their own state and slots.** `@children` becomes `crui::tree_node auto` parameters of a part; a part with state of its own is planned.
- **A style that follows a color state.** A display follows a state of an enum through its themes (`display.follow`), and a look follows the mode (`crui::mode_look`), but a style property bound to a state of a colour is missing. The printer port has one of Slint's four themes.
- **Gradients.** A gradient is vertical or horizontal. Diagonal and multi-stop gradients are missing.
- **Translations.** `@tr` has no counterpart yet.

## Next

- [Quick start](quick-start.md) builds a screen in one file.
- [Themes](themes.md) covers tokens and the look of widgets.
- [Port walkthrough: the Slint printer panel](port-slint-printer.md) shows pages that slide in, a queue and bound controls, with the decisions made.
- The code of that port is `examples/ports/slint/printer`.
