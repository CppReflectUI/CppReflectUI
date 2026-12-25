# Text that its font can draw

The compiler checks that the font of every fixed text has a glyph for each of its characters. A letter that the font does not have stops the build, and the message names the text, the letter and the font. On a device LVGL draws an empty box there, or nothing.

Header: `<crui/crui.hpp>`, the core; `<crui/font.hpp>` and `<crui/scaled_font.hpp>` for the fonts of the examples, `<crui/icons.hpp>` for the names of icons.

## The smallest example

There is nothing to write. This screen does not compile:

<!-- snippet: tests/fail/glyphs_missing.cpp -->
```cpp
// A character that LVGL's own font does not have.
#include <crui/crui.hpp>

constexpr auto ui = crui::label({.text = "Piątek"});

void build(crui::obj screen) { crui::place<ui>(screen); }
```

<!-- message: glyphs_missing -->
```text
error: static assertion failed: crui: the label 'Piątek' cannot be drawn whole: LVGL's own font Montserrat has no 'ą' (U+0105). Give the text a font of your own that has it: .style = {.text_font = ...} (docs/fonts.md).
```

## How it works

Where a tree is mounted, the compiler walks it once. It carries the font downward as LVGL inherits it, from the theme, the `.look`, the `.style` and the widget around, and looks up every character of every constant text in the font that draws it.

- **Which texts**: the `.text` of a label, a button's label, a checkbox, a dropdown and a text area, the options of a dropdown and a roller, a placeholder, and an icon. Of a number that follows a state, the ten digits and the words beside it.
- **Which fonts**: the font at rest and the one that a state names, such as `crui::on("pressed", {.text_font = ...})`; the font of a roller's selected row and of a placeholder; the font of the list that a dropdown opens, which is that of the screen.
- **What a font holds** the compiler reads from the font itself where this file draws it, and from its typography token where another file does. LVGL's own Montserrat is known too. A font that falls back to another has the characters of both.
- **A font that it does not know is an error too**, until the code says what the font holds.
- **It costs the program nothing.** The check is gone when the compiler is done.

A text that comes while the program runs is out of the compiler's sight. For that there is `crui::undrawn_text(display)`, which a [scenario](scenarios.md) watches while the program runs.

## Say on the token what the font holds

A project draws each font in a file of its own, and the other files know only its name ([Fonts](fonts.md#fonts-of-a-project-in-several-files)). So the typography token says which characters the font holds. The file that draws the font reads them there, and so does every file that names it:

```json
"currency": {
  "$value": {"fontFamily": "{font.text}", "fontSize": {"value": 13, "unit": "px"}, "fontWeight": 600,
             "letterSpacing": {"value": 0, "unit": "px"}, "lineHeight": 1.3846},
  "$extensions": {"io.github.cppreflectui": {"extra_characters": "\u20ac"}}
}
```

Write a character outside ASCII by its number, `\u20ac` for the euro sign: `#embed` puts the file into a text of `char`, and GCC refuses other bytes there. Design tools leave `$extensions` as it is.

One of these goes under `$extensions`, `io.github.cppreflectui`:

| Key | The font holds |
|---|---|
| none | the characters from the space to the tilde |
| `"extra_characters": "\u20ac\u00b7"` | those, and these |
| `"characters": "0123456789:"` | these and no others |
| `"icons": "check gear"` | the icons of these names ([Icons](icons.md)); a file with a tree in this font includes `<crui/icons.hpp>` |

A text with a letter that the token does not name stops the build, with the line to change:

<!-- message: glyphs_named -->
```text
error: static assertion failed: crui: the label 'Piątek 5 €' cannot be drawn whole: the font text.title has no 'ą' (U+0105). Add it to the typography token text.title: "$extensions": {"io.github.cppreflectui": {"extra_characters": "\u0105"}}.
```

A typeface in the file of a font that names other characters than the token is a compile error, because no other file could know them.

## Say what an unknown font holds

The compiler cannot look into a font that the device draws (`crui::scaled_font`), a `crui::sized_font` of another file, or a font of LVGL's converter in a file of C. Say what it holds, beside the font: `crui::font_holds(...)`. The icons of the watch's launcher grow with the finger; one file draws their sizes, and the set of characters is a constant that this file and the launcher share:

<!-- snippet: examples/watch/screens/launcher.cpp tile_font -->
```cpp
      crui::icon<Icon>(
        {.style = crui::style({.text_font = crui::bind(tile_icons, icon_side<At>)}) |
                  crui::font_holds(tile_glyphs)}
      ),
```

A build of LVGL whose default font is one of your own is the same case: name a font in the theme's `.screen`, or state what it holds.

The compiler believes the statement and checks the text against it. It does not replace what the compiler knows: for a font that it can read, the font decides.

Where nothing can be said, say why: `crui::glyphs_unchecked<"the file holds every letter of Europe">` leaves out the widget and the widgets in it. An empty reason does not compile. Both hold in every state, so they stand beside `crui::on`, not in it, and a theme cannot hold them.

## What the compiler checks

A font that is drawn in this file, for a clock:

<!-- snippet: tests/fail/glyphs_drawn.cpp -->
```cpp
// A font of this file, drawn for a clock.
#include <crui/crui.hpp>
#include <crui/font.hpp>

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

using namespace crui::units;

constexpr auto ui = crui::label({.text = "21%", .style = {.text_font = crui::raw(crui::font<barlow_ttf>(24 * px, "0123456789:"))}});

void build(crui::obj screen) { crui::place<ui>(screen); }
```

<!-- message: glyphs_drawn -->
```text
error: static assertion failed: crui: the label '21%' cannot be drawn whole: its font has no '%' (U+0025). Draw the font with it: crui::ascii_plus<"%"> as the characters of its crui::typeface or crui::font.
```

A font that the device draws:

<!-- snippet: tests/fail/glyphs_device.cpp -->
```cpp
// A font that the device draws.
#include <crui/crui.hpp>
#include <crui/scaled_font.hpp>

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

using namespace crui::units;

constinit crui::scaled_font growing{barlow_ttf, crui::raw(24 * px)};

constexpr auto ui = crui::label({.text = "Save", .style = crui::style({.text_font = crui::bind(growing)})});

void build(crui::obj screen) { crui::place<ui>(screen); }
```

<!-- message: glyphs_device -->
```text
error: static assertion failed: crui: the compiler cannot tell whether the label 'Save' can be drawn whole: its font is drawn while the program runs, or follows a state. Say which characters the font holds: .style = ... | crui::font_holds("0123456789"). If nothing can be said, say why: crui::glyphs_unchecked<"the file holds every letter of Europe">.
```

The other mistakes are the tests `glyphs_*` of `tests/fail/`: an icon that the token does not name, a list that a dropdown opens in another font, a page of another file in a widget with a font of its own, a statement in a theme or in `crui::on`, and a statement that says nothing.

## What it does not check

The check reads a constant tree. It says nothing about these, and gives no message for them:

- A text that follows a state, a field of a row, and the words of a format in `crui::computed`: only the digits of a number and the words beside it are known. The minus of a negative number is not looked up.
- The symbols that LVGL draws by itself: the arrow of a dropdown and the tick of a checkbox. A font of your own has no arrow, so a dropdown in it shows an empty box; [Signal's fonts](themes.md) are such fonts.
- The texts of a keyboard, a button matrix, a table, a calendar, a scale, a span group, a tab view and a list, and the digits of a spinbox.
- What the program changes later: `view.set({...})`, a widget made at run time, a document of `crui::runtime`, `crui::painted`, and everything done through `raw()`.
- A tree mounted in a widget that has a font of its own: the walk starts with the font of the screen.
- Whether a statement is true, and whether two glyphs look right beside each other.

## Turn it off

A program that shows its texts some other way sets the key `rules.undrawn_text` of the [settings file](settings.md) to `true`:

```json
{"rules": {"undrawn_text": true}}
```

## What it costs

At run time nothing. At compile time the walk is part of every file that mounts a tree; [the research note](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/app-rules.md#what-the-glyph-rule-costs) has the measurements.

## Rules

<!-- rules: checked-14 checked-15 -->
- [`checked-14`](rules.md#checked-14): Say which characters a font holds on its typography token, not in the file that draws it: `extra_characters`, `characters` or `icons`.
- [`checked-15`](rules.md#checked-15): State what a font holds beside it when the compiler cannot read it: `crui::font_holds(characters)`. Use `crui::glyphs_unchecked` only when nothing can be said.
<!-- rules: end -->

## Names

`crui::font_holds` and `crui::glyphs_unchecked`, both in the core.
