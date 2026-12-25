# Icons

An icon is a character of an icon font. CppReflectUI knows the names of Phosphor's icons, checks each one where it is written, and draws a font of only the icons you name.

Header: `<crui/icons.hpp>`; `<crui/font.hpp>` for the font that draws them; `<crui/icons_font.hpp>` for the file of that font.

An icon is in `#include <crui/icons.hpp>`, and the file of its font in `#include <crui/icons_font.hpp>`, which only the file that draws the font includes. The font is made by `#include <crui/font.hpp>` (see [Which header](which-header.md)).

![A Back button with an arrow, a number with a minus and a plus, and a gear](media/icons.png)

## The smallest example

<!-- snippet: examples/icons/main.cpp tree -->
```cpp
constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {320 * px, 240 * px}},
  crui::row(
    {.flex_align = {"center", "center", "center"}, .size = {300 * px, 60 * px}},
    crui::icon<"arrow-left">({.style = {.text_color = tok.color.accent, .text_font = icon_font}}),
    crui::label({.text = " Back", .style = {.text_color = tok.color.ink, .text_font = label_font}})
  ),
  crui::row(
    {.flex_align = {"center", "center", "center"}, .size = {300 * px, 60 * px}},
    crui::icon<"minus">({.style = {.text_color = tok.color.ink, .text_font = icon_font}}),
    crui::label(
      {.text = " 2 cups ", .style = {.text_color = tok.color.ink, .text_font = label_font}}
    ),
    crui::icon<"plus">({.style = {.text_color = tok.color.ink, .text_font = icon_font}})
  ),
  crui::icon<"gear">({.style = {.text_color = tok.color.accent, .text_font = icon_font}})
);
```

`crui::icon<"arrow-left">` is a label whose text is the icon. Its font and colour come from its style, as for any label.

## How it works

The font holds only the icons you name, as a font of any other characters does. The typeface says which file draws the icons and which icons the font holds:

<!-- snippet: examples/icons/main.cpp type -->
```cpp
constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = crui::tokens<tokens_json>;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

constexpr auto type = crui::typeface({
  {"Barlow", 500, barlow_ttf},
  {"Phosphor",
   700,
   crui::icons::phosphor_bold_ttf,
   crui::glyphs<"arrow-left", "gear", "plus", "minus">},
});

constexpr auto label_font = type(tok.text.label);
constexpr auto icon_font  = type(tok.icon.md);
```

- `crui::icons::phosphor_bold_ttf`, from `<crui/icons_font.hpp>`, is the file of Phosphor Bold, which the library carries. It is under the MIT licence (`include/crui/icons/LICENSE-Phosphor.txt`).
- `crui::glyphs<"arrow-left", "gear">` is the list of characters for the typeface's fourth value. Four icons make a font of four glyphs. A font of icons that is drawn in a file of its own names them on its token instead, `"icons": "arrow-left gear"` ([Text that its font can draw](glyphs.md#say-on-the-token-what-the-font-holds)).
- The size, the family and the weight of the icons are a typography token, `icon.md`: the token file decides how large the icons are, as it does for text.

## What you can do

- `crui::glyph<"gear">` is the text of one icon, for `.text` of a label: `crui::label({.text = crui::glyph<"gear">, .style = {.text_font = icon_font}})`.
- `crui::icon<"gear">({...})` takes the properties of a label and sets its text.
- An icon is text: `.text_color` tints it, and the size is the font's.

## What the compiler checks

A name that is no icon stops the build and offers the nearest names:

<!-- message: icon_unknown_name -->
```text
error: constexpr message: crui: there is no icon 'arow-left' in Phosphor. Did you mean 'arrow-left'? The nearest names: arrow-left, caret-left, align-left, copyleft, arrow-down.
```

## What it costs

- A file that names icons pays for the table once, about <!-- number: measured.derived.icons_table_g|1 -->0.2<!-- /number --> G instructions, and about <!-- number: measured.derived.icons_each_g|2 -->0.01<!-- /number --> G for each icon: eight icons add <!-- number: measured.derived.icons_eight_g|1 -->0.3<!-- /number --> G to a file that costs <!-- number: measured.derived.core_g|1 -->9.6<!-- /number --> G with nothing in it. The font file is a header of its own, because embedding it costs 1 G in each file that reads it.
- A font of a few icons draws in well under a second (24 px, four glyphs).
- On the device, nothing but the glyph pictures: the font file does not reach the program.

## Limits

- Phosphor's Bold weight only. Other weights and other icon sets are not built.
- An icon and words in one label need two labels in a row.
