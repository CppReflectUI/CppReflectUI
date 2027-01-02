# From a design to a device

How a design reaches a device with CppReflectUI, shown on the watch: the design is stated once, as data that a design tool opens, the compiler builds every screen from it and checks every screen against it, and the same screens are proved on a desk and on the board.

Header: none of its own. It uses `<crui/crui.hpp>`, `<crui/look.hpp>` and `<crui/signal.hpp>`.

It is written for the people who decide how a product's look is kept: a designer, and the lead of the team that builds it. [What it took to build a watch](watch-case-study.md) is the record of the whole product.

![The quick settings of the watch: eight tiles of one look](media/watch-quick-settings.png)

## The chain

| Step | What it is | What holds it |
|---|---|---|
| A design system | Signal, which comes with CppReflectUI: colours, spaces, type and motion, kept in a design tool and as a copy in the repository | A test fails when the copy and its record differ ([Design tools](design-tools.md)) |
| The product's tokens | One file of the watch, <!-- number: count.watch_tokens -->594<!-- /number --> tokens in the Design Tokens Format 2025.10, read over Signal's dark file: its colours name Signal's | A test checks every token file against the format's official schemas |
| A mock-up | [The watch's mock-up](../design/watch/README.md), a page in a browser whose layout is formulas of the tokens' values | A person compares it with the pictures below |
| Looks | An element names what it is, `crui::look<"tile">`, and the token file says how that looks | A name that the file has no group for does not compile ([Looks](looks.md)) |
| Screens | <!-- number: count.watch_screens -->24<!-- /number --> screens written from looks and tokens | The compiler refuses a value that is no token, a text that cannot be read, a target too small for a finger and a letter the font lacks (below) |
| Pictures | A scenario drives each screen as its wearer does and takes a picture after every step | <!-- number: count.watch_scenarios -->90<!-- /number --> scenarios, each a test of every pull request ([Scenarios](scenarios.md)) |
| The device | The same pages on the board | Of the <!-- number: proof.watch.scenarios -->85<!-- /number --> scenarios that run on the board, <!-- number: proof.watch.passed -->85<!-- /number --> passed in their newest run |
| A manual | A page for the wearer, in which a tool fills in the steps and pictures of the scenarios that passed | A test fails when the page is not what the tool writes ([A manual](manual.md)) |

## The design is data that the compiler reads

The token file is plain Design Tokens Format, so a design tool opens and writes it ([Design tools](design-tools.md)). The program embeds the file, and the compiler reads it: a token is a typed constant, `tok.size.target` is a length and `tok.duration.tumble` a time, and a token that the file does not have is a compile error ([Design tokens](tokens.md)).

Nothing of the file is read on the device. The device holds no parser for it and no copy of it: each value that a screen uses is a constant in the program.

The project says once which themes its displays use and what a finger needs. Both are the design's own values, here the dark theme of Signal from `<crui/signal.hpp>`:

<!-- snippet: examples/watch/design/design.hpp look -->
```cpp
// The look of the display: the compiler checks with it that every text can be read.
template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark>;
```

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

## A screen says what things are

A screen names looks and tokens. It holds no colour, no font and no size of its own, so a change of the design is a change of the token file and of no screen. The torch of the watch, whole:

<!-- snippet: examples/watch/screens/torch.cpp torch -->
```cpp
constexpr auto torch = crui::group(
  {
    .checked    = crui::bind(torch_on),
    .scroll_dir = "none",
    .style      = crui::look<"torch">,
    .on_clicked = [] { torch_on = !torch_on.get(); },
  },
  now,
  crui::label({
    .align  = "center",
    .hidden = crui::bind(torch_on),
    .text   = "TAP FOR LIGHT",
    .style  = crui::look<"muted"> | label_text,
  })
);
```

![The torch of the watch, before it is lit](media/watch-torch.png)

## What the compiler refuses

Each of these stops the build, on the desk, on the board and in every pull request. The messages are the compiler's own, and a test pins each of them.

**A value that is no token.** A style takes design tokens only.

<!-- message: style_needs_token -->
```text
error: static assertion failed: crui: wrong value for this property. It takes a design token (for example tok.space.md) or crui::raw(...), holding a length (120 * crui::px, 50 * crui::pct or crui::size_content). You gave crui::length. A bare value is no token: write crui::raw(...) around it, or take it from the token file.
```

**A text that cannot be read.** The compiler works out the contrast of every text on its ground, from the theme, the looks and the styles, against the limits of WCAG 2.2 ([Text that can be read](contrast.md)).

<!-- message: contrast_low -->
```text
error: static assertion failed: crui: the label 'Save' cannot be read: #888888 on #ffffff is a contrast of 3.5, and text needs 4.5 (WCAG 2.2). Give the label another text_color or bg_color.
```

**A target too small for a finger.** On the watch that is 9 mm, the token `size.target` ([Large enough for a finger](touch-size.md)).

<!-- message: touch_low -->
```text
error: static assertion failed: crui: the button 'Save' is too small for a finger: its height is 40 px. What a finger presses is at least 48 by 48 px (crui::touch_target). Give it a larger .size, or let the finger press around it: .ext_click_area = 4. If it must stay so, say why: .style = ... | crui::touch_unchecked<"sixteen keys share a small face">.
```

**A letter that the font cannot draw.** A device would draw an empty box there ([Text that its font can draw](glyphs.md)).

<!-- message: glyphs_missing -->
```text
error: static assertion failed: crui: the label 'Piątek' cannot be drawn whole: LVGL's own font Montserrat has no 'ą' (U+0105). Give the text a font of your own that has it: .style = {.text_font = ...} (docs/fonts.md).
```

A look that names no group of the token file is refused the same way, with the groups that the file has and the nearest name. A text that must not ship, such as a sample name, is caught one step later and not by the compiler: a project that lists such texts has its build fail after the link ([Text that must not ship](shipped-text.md)).

## An exception is written down

A rule that cannot be bent is worked around, and a rule that is bent in silence is lost. So each exception is a word in the code that a search finds, and it carries its reason.

The watch's own sources hold <!-- number: count.watch_raw_values -->1<!-- /number --> value written beside the token file (`crui::raw`, a turn of a quarter) and <!-- number: count.watch_unchecked -->2<!-- /number --> exemptions from a check. One is above: the keys of the calculator are smaller than a target, because sixteen keys and a result share the round face.

## What a team gets from it

- **One source.** The design tool and the program read the same file. A value is changed there, and in no screen.
- **Limits that hold for every screen, in every build.** Contrast and target size are checked where the screen is compiled, and not in a review at the end.
- **Nothing to parse on the device.** The design is constants in the program: no file of it is read at run time, so none can be missing, damaged or changed there.
- **Exceptions that can be counted.** The numbers above are counted from the code each time this page is written.
- **Proof a person can read.** The pictures of the manual come from the scenarios that passed, on the same pages that run on the board.

## Not done yet

- **Nothing compares the mock-up with the built screens.** A person does, with the pictures of the scenarios.
- **Three screens of the mock-up are not built**: the gallery of faces, the game and the animated face.
- **A change made in the design tool is not seen by a check.** The checks compare the repository's copy with its record, and a skill compares the copy with the tool and brings a change over ([Design tools](design-tools.md)).
- **`$extends` of the token format is not read yet.** A look of a group that has it is a compile error.
- **The checks have limits of their own**, which their pages list.
- **It is a preview.** Version 1.0 is not released ([Stability and versions](stability.md)).
