# Fonts

The compiler reads a TrueType file and makes the font. The device gets glyph pictures in read-only memory: no heap, no code that draws outlines, and no converter to run.

Header: `<crui/font.hpp>`; `<crui/look.hpp>` for `crui::font_of`; `<crui/scaled_font.hpp>` for a size known at run time.

A font made by the compiler is in `#include <crui/font.hpp>`, and a font drawn on the device in `#include <crui/scaled_font.hpp>` (see [Which header](which-header.md)).

![A screen with the title "Wake up" in Barlow, the time 06:45 in large Barlow Condensed digits, and a line of small text](media/fonts.png)

## Embed the files

<!-- snippet: examples/fonts/main.cpp files -->
```cpp
constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr unsigned char condensed_ttf[] = {
#embed "fonts/BarlowCondensed-SemiBold.ttf"
};
```

The file must have TrueType outlines: a `.ttf`. Its licence says whether its glyphs may go into a device; Barlow's does (SIL Open Font License).

## Say which file each family is

A font is part of the design, so its family, weight and size come from a typography token. A typeface says which file a family and weight is.

<!-- snippet: examples/fonts/main.cpp typeface -->
```cpp
constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = crui::tokens<tokens_json>;

constexpr auto type = crui::typeface({
  {"Barlow", 500, barlow_ttf},
  {"Barlow Condensed", 600, condensed_ttf, "0123456789:"},  // only what a clock shows
});

constexpr auto label   = type(tok.text.label);
constexpr auto title   = type(tok.text.title);
constexpr auto numeral = type(tok.text.numeral);
```

- `type(token)` makes the font the token asks for. Keep it in a `constexpr` variable: the compiler draws it once.
- A file holds the characters from the space to the tilde. Name others, in UTF-8, as the fourth value. The clock digits above need eleven characters, not ninety-five.
- The same file, size and characters are one font in memory, however often you ask.

The tokens of this example are [examples/fonts/tokens.json](../examples/fonts/tokens.json).

## More than the default characters

A font holds the characters from the space to the tilde, and only what you name when you name any. A price with a euro sign, or a line with a middle dot, needs more than that, and naming them alone would leave out the letters. `crui::ascii_plus<"...">` is the default characters and the ones you add:

<!-- snippet: tests/font.cpp extra -->
```cpp
constexpr auto price_type = crui::typeface({{"Montserrat", 400, barlow_ttf, crui::ascii_plus<"€·">}});
constexpr auto price = price_type(tok.text.body);  // the default characters, and the euro sign and the middle dot
```

- It goes where the characters go: the fourth value of a typeface entry, or `crui::font<ttf>(size, crui::ascii_plus<"€·">)`. A font that is drawn in a file of its own takes them from its token ([below](#fonts-of-a-project-in-several-files)).
- Each extra character costs what one of the 95 costs: about <!-- number: measured.derived.font_per_char_g|1 -->1.0<!-- /number --> G instructions of the compiler and about 120 bytes of flash at 16 px (measured with Barlow Medium). Two extra characters make a font <!-- number: measured.derived.font_two_extra_percent|1 -->3.5<!-- /number --> percent slower to build and 240 bytes larger.
- The first character outside the range turns the character map into a list: 2 bytes for each character of the font, about 200 bytes once, and LVGL finds a glyph by a search in the list and not by its place. Characters up to U+FFFF, 255 in all.
- `crui::latin1` is the default set and the accents of Latin-1 (U+00A0 to U+00FF), 191 characters, and `crui::latin1_plus<"€">` adds more: a text in French, German, Spanish, Italian or Portuguese. **It is the dear one**: 96 more glyphs than the default set cost about <!-- number: measured.derived.font_latin1_extra_g|0 -->86<!-- /number --> G instructions of the compiler (a build of <!-- number: measured.font_16_latin1.g|0 -->149<!-- /number --> G and <!-- number: measured.font_16_latin1.peak_gb|1 -->2.0<!-- /number --> GB for one font at 16 px, against <!-- number: measured.derived.font_16_g|0 -->63<!-- /number --> G and <!-- number: measured.font_16.peak_gb|1 -->0.9<!-- /number --> GB) and about 12 KB of flash for each font and size. Name the few accents that a text needs with `crui::ascii_plus<"éè">` when it needs a few.
- Latin-1 stops at U+00FF. Polish (ą ć ę ł ń ś ź ż), Czech, Turkish and the euro sign are outside it: name them with `crui::ascii_plus` or `crui::latin1_plus<"ąćęłńśźż€">`.
- A character the file lacks stops the build and names it. Text that is not UTF-8 stops it, and so do more than 255 characters.

## Use them

<!-- snippet: examples/fonts/main.cpp tree -->
```cpp
constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {320 * px, 240 * px}},
  crui::label({
    .text  = "Wake up",
    .style = {.text_font = title},
  }),
  crui::label({
    .text  = "06:45",
    .style = {.text_font = numeral},
  }),
  crui::label({
    .text  = "Tomorrow, in 7 hours",
    .style = {.text_font = label},
  })
);
```

## Fonts of a project in several files

`type(token)` draws the font in the file that writes it. A program of many files that asks for the same font in each pays for it in each. Draw each font once, in a file of its own, and name it everywhere else:

<!-- snippet: examples/fonts_split/main.cpp tree -->
```cpp
constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {320 * px, 240 * px}},
  crui::label({
    .text  = "Wake up",
    .style = {.text_font = crui::font_of<"text.title">},
  }),
  crui::label({
    .text  = "06:45",
    .style = {.text_font = crui::font_of<"text.numeral">},
  }),
  crui::label({
    .text  = "Tomorrow, in 7 hours",
    .style = {.text_font = crui::font_of<"text.label">},
  })
);
```

`crui::font_of<"text.title">` is the font of the typography token `text.title`. The name is checked against the token file where it is written, so a typo is a compile error that lists the names there. A file that names a font holds only its address, which is a constant whatever the font holds, so it draws nothing and costs next to nothing.

The font is drawn by one file for each font, `font_text_title.cpp` for this one. It embeds the TrueType file, says which file each family and weight is, and defines the object:

<!-- snippet: examples/fonts_split/font_text_label.cpp font -->
```cpp
#include "design.hpp"

namespace {

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr auto type = crui::typeface({{"Barlow", 500, barlow_ttf}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.label"> = crui::draw<"text.label">(type);
```

- The design header (`design.hpp` in the example) names the token file and holds no font file: `crui::design_of<decltype(tok)>{.tokens = tok}`. Every file includes it.
- **The token says which characters the font holds**, because the files that name it are checked for letters it cannot draw: `"$extensions": {"io.github.cppreflectui": {"extra_characters": "\u20ac\u00b7"}}` for the default ones and more, `"characters": "0123456789:"` for these alone, `"icons": "check gear"` for icons by name. A typeface that names other characters here is a compile error ([Text that its font can draw](glyphs.md)).
- `type(token)` takes the characters of the token too, where the typeface names none.
- Name a font before you define it in the same file, never after: a file that defines a font and names it earlier stops with "specialization after instantiation".
- A font that is named and has no defining file stops the build, before the link, with the name of the file to add: `main.cpp:12: the font 'text.title' has no file that draws it. Add font_text_title.cpp with ...`. `CPPREFLECTUI_CHECK_FONTS=OFF` turns the check off. A library that draws fonts for its users lists their tokens in the property `CPPREFLECTUI_FONTS` of its target.
- Both forms live together. A one-file program and the quick start keep `type(token)`. Switch to the split form when a second file asks for a font that the first draws.
- The picture of the example is the one of the example above, pixel for pixel, and the program holds the same bytes: the section sizes of the linked programs are equal.

What it costs, on the same machine, as instructions of the compiler:

| File | In place (`examples/fonts`) | In files (`examples/fonts_split`) |
|---|---|---|
| The screen, three fonts | 164 G | 44 G |
| One file that draws a font (16 px, 28 px, a clock) | none | 65 G, 72 G, 26 G |

A file that names a font costs about 0.08 G more for each distinct name, for the check against the token file. The files that draw the fonts compile side by side.

## A font without a token

A font that no token names is an exception to the design, and the code says so:

```cpp
constexpr auto odd = crui::font<barlow_ttf>(18 * px);

crui::label({.text = "18 px, once", .style = {.text_font = crui::raw(odd)}})
```

Without `crui::raw` the build stops:

```text
error: static assertion failed: crui: wrong value for this property. It takes a font from a
typography token (`type(tok.text.title)` with a crui::typeface, see crui/font.hpp), or
crui::raw(font) for a font that no token names. You gave const _lv_font_t*.
```

## A size that changes while the program runs

A font made by the compiler has one size. Where the size is only known on the device, `crui::scaled_font` lets the device draw the glyphs. A style binds to it, as a property binds to a state:

<!-- snippet: examples/scaled_font/main.cpp font -->
```cpp
constinit crui::scaled_font reading{barlow_ttf, tok.text.label};  // the size of the token: 16 px

constexpr auto ui = crui::column(
  {.size = {320 * px, 240 * px}},
  crui::label({
    .id    = "reading",
    .text  = "21.5",
    .style = crui::style({.text_font = crui::bind(reading)}) | crui::font_holds("0123456789."),
  })
);
```

<!-- snippet: examples/scaled_font/main.cpp resize -->
```cpp
  reading.resize(tok.text.title);      // 28 px: the label follows
  reading.resize(crui::raw(31 * px));  // a size that no token names
```

- The compiler cannot look into the file for the device, so `crui::font_holds("0123456789.")` says which characters of it the text may count on ([Text that its font can draw](glyphs.md#say-what-an-unknown-font-holds)).
- Its size comes from a typography token too. A size that no token names is `crui::raw(...)`.
- It needs LVGL's TinyTTF, which is off by default. Turn it on before CppReflectUI is added: `set(CPPREFLECTUI_TTF ON)`.
- The device pays for it: the whole font file in flash, TinyTTF's code, and heap for the glyphs it has drawn.
- A theme cannot hold such a font, because a theme is a constant.

## A size from a few drawn by the compiler

Where the size changes within a range that you know, the compiler draws a font for each step of it, and the device only picks one:

```cpp
// 20, 22, ... 28 px, the digits only
constexpr auto digits = crui::font<barlow_ttf>.sizes(20 * px, 28 * px, "0123456789");

constinit crui::state size{20 * px};
crui::label({.text = "12", .style = crui::style({.text_font = crui::bind(digits, size)})})
```

- The size comes from a `crui::state` or a `crui::computed` of a length. A size between two fonts takes the smaller one, so a text never grows past the room you computed for it.
- The third value names the characters, and the fourth the step: `sizes(20 * px, 40 * px, "0123456789", 4 * px)`. The step is 2 px when you leave it out.
- Each size is a font of its own in flash. Name only the characters you show.
- It binds in the `.style` of a widget in a constexpr tree, as other bound values do.

A range is the most expensive thing a file can draw, so draw it in a file of its own when it is large. A header declares it with `extern`, every other file names it and draws nothing, and the file that defines it sees the declaration too:

<!-- snippet: tests/sized_font_file.cpp shared -->
```cpp
extern const crui::sized_font shared_digits;  // the header's line: without it, a const stays in its file

constinit const crui::sized_font shared_digits = crui::font<barlow_ttf>.sizes(20 * px, 24 * px, "0123456789", 4 * px);
```

## What a font costs

Barlow Medium with its 95 characters, measured on <!-- number: measured.date -->2026-12-02<!-- /number --> with [docs_measure.py](https://github.com/CppReflectUI/CppReflectUI/blob/main/tools/docs_measure.py): the instructions that a file pays on top of the core, and a size in flash from an earlier measurement.

| Size | Compile time, G instructions | In flash |
|---|---|---|
| 14 px | <!-- number: measured.derived.font_14_marginal_g|0 -->53<!-- /number --> | about 5 KB |
| 24 px | <!-- number: measured.derived.font_24_marginal_g|0 -->58<!-- /number --> | about 10 KB |
| 48 px | <!-- number: measured.derived.font_48_marginal_g|0 -->76<!-- /number --> | about 32 KB |

- The font file itself does not reach the program.
- Kerning pairs add three bytes each. Barlow Medium at 32 px has 748 among these characters.
- The characters cost more compile time than the size does. A font of sixteen characters at 16 px takes <!-- number: measured.font_16_sixteen.g|0 -->19<!-- /number --> G instructions, against <!-- number: measured.font_16.g|0 -->63<!-- /number --> G for the 95.
- A large font costs memory in the compiler. Barlow Condensed with 95 characters at 208 px takes <!-- number: measured.font_208.g|0 -->401<!-- /number --> G instructions and <!-- number: measured.font_208.peak_gb|1 -->2.3<!-- /number --> GB.
- Make each font in one file, so that only that file pays the compile time: see "Fonts of a project in several files".
- Each font drawn in place keeps about 0.7 GB of the compiler's memory until the file's next function definition: GCC cleans up its constant evaluation only after a function. `crui::font_of` bounds this too, with one font in each file. A one-file program that draws many fonts in place can put a function definition after each font instead. Ten fonts in one file peaked at 4.45 GB, and at 0.98 GB with these lines (measured on 2026-11-28 with `-c`; `-fsyntax-only` frees nothing, so it shows the larger number):

```cpp
constexpr auto label = type(tok.text.label);
[[maybe_unused]] int after_label() { return 0; }  // the compiler frees the label's work here
constexpr auto title = type(tok.text.title);
[[maybe_unused]] int after_title() { return 0; }
```

## Rules and limits

- Sizes are from 4 px to 255 px, and a font holds at most 255 characters.
- There is no hinting. Very small sizes are a little softer than a font made with LVGL's converter.
- Kerning is read from the file's `kern` feature (GPOS). Kerning that differs by script is not read.
- OpenType files with CFF outlines (`.otf`) are refused with a message.
- A character the file lacks stops the build and names the character.
- The compiler draws each glyph in a constant evaluation of its own, so a font needs no raised `-fconstexpr-ops-limit`, and CppReflectUI sets none. The largest font measured, Barlow Medium with 95 characters at 255 px, needs at most 28 million operations of the 33.5 million GCC allows.
- The pixels of a font take at most 1 MB, the most LVGL's format can address. A larger font stops the build and says how many bytes it needs.
