# The tree and its widgets

A screen is one constant: a tree of widgets that the compiler checks and `crui::mount` builds.

Header: `<crui/crui.hpp>`, the core.

## The smallest example

This is the screen of the [quick start](quick-start.md):

<!-- snippet: examples/quick_start/main.cpp tree -->
```cpp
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

Each widget takes its properties in braces first, then its children as further arguments. The label inside the arc follows `speed`, and the button's handler `reset` sets it.

## How it works

`crui::props<"arc">` is a struct that C++26 reflection builds from LVGL's own C API. It has one member for each `lv_arc_set_*` and `lv_obj_set_*` function, and one for each event, such as `on_clicked`. Nothing is written by hand, and nothing is generated offline.

A tree is a `constexpr` value. `crui::mount<ui>(parent)` reads it at compile time, builds the widgets and returns the object that owns them. An optimized build holds only the LVGL calls for the properties that are set.

The members of a props struct come in four groups: the id, the properties, the styles, the handlers. Each group is in alphabetical order, so a list reads `.id`, `.range`, `.value`, `.style`, `.on_clicked`. C++ wants designated initializers in the order of the members, so a list is written in that order.

A node calls its setters in the same order, except where LVGL needs another. A button matrix's map runs first, and a text area's cursor position last; one table in the library says which, and why.

[Where a tree lives](mounting.md) says where the mounted object can be.

## What you can do

### Nest widgets, and name the pieces

A screen lists named pieces: a constant for a widget, or a function that returns a piece of tree. Here `cups_text` is a constant, and `stepper<cups>` a part that takes it.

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

Keep each piece small, at most about three levels deep, and let the screen list them.

### Reach a widget that has no short name

`crui::widget<"buttonmatrix">({...})` reaches any widget of LVGL by its name. `crui::place<ui>(screen)` builds a tree that keeps nothing at run time, and leaves its widgets to the screen.

<!-- snippet: examples/lvgl/widgets/buttonmatrix_map.cpp -->
```cpp
#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// A 3 by 3 keypad: the "\n" entries end a row, and the last entry is null.
// The widget keeps a pointer to the map, not a copy.
constexpr const char* const keypad[] = {
  "1", "2", "3", "\n", "4", "5", "6", "\n", "7", "8", "9", nullptr
};

constexpr auto ui = crui::widget<"buttonmatrix">({
  .align = "center",
  .map   = keypad,
  .size  = {90 * pct, 200 * px},
});

}  // namespace

void widgets::buttonmatrix_map(crui::obj screen) { crui::place<ui>(screen); }
```

### Lay the tree out

`python3 tools/format_ui.py <files>` runs clang-format with the repository's `.clang-format`, then a pass that changes white space only. A property list that ends with a comma gets one property per line; one without it stays on one line while it fits.

### Put the properties in order

`python3 tools/order_properties.py <files>` moves the properties of existing code into the order of the props. It skips a list with a comment between its properties, and says so.

## What the compiler checks

A property out of order is named:

<!-- snippet: tests/fail/props_wrong_order.cpp -->
```cpp
#include <crui/crui.hpp>
// The id comes first: a property before it is out of order, and GCC says so.
constexpr auto ui = crui::label({.text = "x", .id = "title"});  // order on purpose
```

<!-- message: props_wrong_order -->
```text
tests/fail/props_wrong_order.cpp:3:30: error: designator order for field 'crui::detail::props_of<crui::detail::fixed<6>{"label"}, void>::type::id' does not match declaration order in 'crui::detail::lazy_props<crui::detail::fixed<6>{"label"}, void>' {aka 'const crui::detail::props_of<crui::detail::fixed<6>{"label"}, void>::type'}
```

A wrong value says what the property takes and what you gave:

<!-- message: props_needs_unit -->
```text
error: static assertion failed: crui: wrong value for this property. It takes a width or x (120 * crui::px, 50 * crui::pct or crui::size_content, not a vertical length). You gave int.
```

A misspelled name of an LVGL value lists the right ones:

<!-- message: enumerator_unknown_name -->
```text
error: constexpr message: crui: align has no value 'centre'. Its values: default, top_left, top_mid, top_right, bottom_left, bottom_mid, bottom_right, left_mid, right_mid, center, out_top_left, out_top_mid, out_top_right, out_bottom_left, out_bottom_mid, out_bottom_right, out_left_top, out_left_mid, out_left_bottom, out_right_top, out_right_mid, out_right_bottom.
```

A widget that does not exist stops the build too (`unknown_widget`), and so does an id the tree does not have (`unknown_id`).

A misspelled property is not named. GCC 16.2 says `no match for call to '(const crui::detail::factory<...>) (<brace-enclosed initializer list>)'` and points at the line. The [editor stubs](editor-support.md) mark the name itself.

## What it costs

| Cost | What we know | Where it comes from |
|---|---|---|
| Processor time | not measured yet | not measured yet |
| RAM | A tree is a constant. At run time CppReflectUI keeps only what the mounted object holds, which the compiler sizes. | [mounted_storage.cpp](https://github.com/CppReflectUI/CppReflectUI/blob/main/tests/mounted_storage.cpp), from the test |
| ROM | not measured yet | not measured yet |
| Stack | not measured yet | not measured yet |
| Compile time | A widget kind costs a file about <!-- number: measured.derived.kind_first_g|1 -->4.8<!-- /number --> G instructions the first time it appears, and each further node about <!-- number: measured.derived.node_g|1 -->0.2<!-- /number --> G. | [docs_measure.py](https://github.com/CppReflectUI/CppReflectUI/blob/main/tools/docs_measure.py), measured <!-- number: measured.date -->2026-12-02<!-- /number --> |

## Rules

<!-- rules: no-boilerplate-1 checked-2 expressive-6 expressive-7 -->
- [`no-boilerplate-1`](rules.md#no-boilerplate-1): Write a screen as one constant tree, `constexpr auto ui = crui::column(...)`, and mount it; never create its widgets one by one.
- [`checked-2`](rules.md#checked-2): Write an LVGL enumerator as its name in quotes, `.align = "center"`; a misspelled name stops the build and lists the right ones.
- [`expressive-6`](rules.md#expressive-6): Build a screen from named pieces: small constants, each at most about three levels deep, that the screen lists.
- [`expressive-7`](rules.md#expressive-7): Write a tree in the call form and let clang-format lay it out: the children as arguments, two spaces, and a trailing comma after a property list when it should have one property per line.
<!-- rules: end -->

## Limits

- A node sets each property once. A setter that LVGL calls several times, such as one for a table's cells, has one value per node.
- A child that LVGL makes with an `add_` function, such as a tab or a chart series, has no node yet.
- A tree has one root; `crui::place` puts several trees on one screen.

What is planned for the tree is on the [status page](https://cppreflectui.github.io/status.html).

## Names

`<crui/crui.hpp>` declares `crui::group`, `crui::column`, `crui::row`, `crui::widget`, `crui::props`, `crui::mount` and `crui::place`, as [headers.json](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/reference/headers.json) lists them. Which properties a widget has, and what each takes, is in the reference data: [lvgl-v9.6.1.json](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/reference/lvgl-v9.6.1.json).
