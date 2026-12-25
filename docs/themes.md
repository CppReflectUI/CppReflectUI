# Themes

A theme gives every widget of a kind its look, so a screen needs no styles of its own. Signal comes with CppReflectUI, and you make your own from a token file.

Header: `<crui/theme.hpp>`; `<crui/look.hpp>`, `<crui/mode_look.hpp>` and `<crui/pointer.hpp>` where the examples use them; `<crui/signal.hpp>`, `<crui/signal_type.hpp>`, `<crui/signal_fonts.hpp>`, `<crui/signal_lamps.hpp>`, `<crui/signal_motion.hpp>` and `<crui/signal_gesture.hpp>` for Signal.

`crui::theme` is in its own header: `#include <crui/theme.hpp>`; Signal's themes are in `<crui/signal.hpp>` (see [Which header](which-header.md)).

| Signal, dark | A theme of your own |
|---|---|
| ![The screen in Signal: black ground, a lime ring at 72 percent and a square lime button](media/theme-signal.png) | ![The same screen in a paper look: cream ground, a red ring and a rounded red button](media/theme-paper.png) |

Both pictures show this screen. It has no style in it.

<!-- snippet: examples/theme/main.cpp tree -->
```cpp
constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {320 * px, 240 * px}},
  crui::label({.text = "Battery"}),
  crui::arc(
    {
      .range = {0, 100},
      .size  = {110 * px, 110 * px},
      .value = 72,
    },
    crui::label({.align = "center", .text = "72 %"})
  ),
  crui::button({.size = {96 * px, 48 * px}}, crui::label({.align = "center", .text = "Charge"}))
);
```

## Use Signal

Signal is the design system of this project. Include it and name it once, in a header that every file with a tree includes. A display with no theme of its own takes it, and the compiler checks with it that every text can be read ([Text that can be read](contrast.md)):

```cpp
#include <crui/signal.hpp>

template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark>;

crui::display display{app, frame};
```

- `crui::signal::dark` is for indoor devices and OLED screens. `crui::signal::day` is for screens read in sunlight.
- The theme covers the screen, boxes, buttons, arcs and bars. The other widgets keep LVGL's look.
- Signal's tokens are there for your own styles: `crui::signal::dark_tokens.color.muted`.
- A button moves its background and its text to a new state together, pressed or checked, in Signal's press time (`motion.duration.press`, 120 ms) along `motion.ease.out`. LVGL's own theme, which lies under Signal's, would move only the background, and 70 ms late: a segment just checked then showed the new text on the old background.

## Use Signal's typefaces

Signal sets numbers and titles in Barlow Condensed and everything else in Barlow. A second header makes these fonts, and two themes that use them.

![Signal with its typefaces. The title LIVING ROOM, the reading 21.5 degrees in large condensed digits, a line of text and a lime button that says HOLD](media/theme-signal-type.png)

```cpp
#include <crui/signal_type.hpp>

template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark_with_type>;

crui::display display{app, frame};
```

- `crui::signal::dark_with_type` and `crui::signal::day_with_type` are `dark` and `day` with Signal's fonts.
- All text is `body`: Barlow at 16 px. The text of a button is `label`: Barlow Condensed at 16 px.
- Text is inherited. A label in a box takes the font of the screen, and a label in a button takes the font of the button.
- The two fonts are `crui::signal::body_font` and `crui::signal::label_font`, for a style of your own.
- The fonts have no glyph for LVGL's symbols. A widget that draws one, such as the arrow of a drop-down list, shows an empty box in its place.

The larger styles are yours to make, once each, in the file that shows them. `crui::signal::type` is Signal's typeface, and `crui::signal::type_tokens` is its typography.

<!-- snippet: examples/signal_type/main.cpp fonts -->
```cpp
// A copy: a reference to the tokens would keep the token file in the program.
constexpr auto text = crui::signal::type_tokens.text;

constexpr auto title = crui::signal::type(text.title);  // 24 px, the space to the tilde
constexpr auto reading =
  crui::signal::numerals(text.numeral_l);  // 72 px, the sixteen characters of a reading
```

<!-- snippet: examples/signal_type/main.cpp tree -->
```cpp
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

- `type` makes a font with the characters from the space to the tilde.
- `numerals` makes a font with sixteen characters: the digits, the point, the colon, the minus, the percent sign, the degree sign and the space. Signal keeps its large numbers in such a font.
- `numerals` holds Barlow Condensed at weight 700 only. A token of another style stops the build.

### Signal's fonts linked once

A program of several files draws no Signal font in any of them. Link the library and include the other header:

```cmake
set(CPPREFLECTUI_SIGNAL_TYPE ON)           # before CppReflectUI is added; the tests turn it on
target_link_libraries(app PRIVATE cppreflectui::signal_type)
```

```cpp
#include <crui/signal_fonts.hpp>      // instead of <crui/signal_type.hpp>

template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark_with_type>;

crui::display display{app, frame};
crui::label({.text = "21.5", .style = {.text_font = crui::font_of<"text.numeral-m", crui::signal::type_design>}})
```

- The names are those of `crui/signal_type.hpp`: `dark_with_type`, `day_with_type`, `body_font`, `label_font`, `type_tokens`. The fonts are the same glyphs, and the pictures are the same pixels. Include one of the two headers in a program, not both: the second stops the build and says so.
- The library draws the eight text styles of Signal, each in a file of its own (`lib/signal_type`). `title`, `label`, `body` and `caption` have the characters from the space to the tilde; the four `numeral-*` sizes have the sixteen of `numerals`. The linker takes only the fonts that the program names.
- A file that includes the header draws nothing: <!-- number: measured.signal_linked_test.g|0 -->91<!-- /number --> G instructions instead of <!-- number: measured.signal_type_test.g|0 -->265<!-- /number --> G for the same screen. The library pays once, <!-- number: measured.derived.lib_font_min_g|0 -->74<!-- /number --> G to <!-- number: measured.derived.lib_font_max_g|0 -->130<!-- /number --> G for each font, side by side.
- `crui::signal::type` and `crui::signal::numerals` exist only in `crui/signal_type.hpp`, since they hold the font files.
- A font of the library is named with the design of Signal, `crui::font_of<"text.title", crui::signal::type_design>`. The build stops, before the link, when a file names one and the program links no library that draws it: `the font 'text.title' of the design crui::signal::type_design has no file that draws it. Link the library that draws it`.

### What the typefaces cost

Compile time measured on <!-- number: measured.date -->2026-12-02<!-- /number --> with [docs_measure.py](https://github.com/CppReflectUI/CppReflectUI/blob/main/tools/docs_measure.py): the instructions of the file of the library that draws the font, which already includes Signal's design. The size in flash is from an earlier measurement, with `-Os`.

| Font | Characters | Compile time, G instructions | In flash |
|---|---|---|---|
| `body` and `label`, 16 px: what the header makes | 95 each | <!-- number: measured.lib_text_body.g|0 -->120<!-- /number --> | 13 KB |
| `type` at `title`, 24 px | 95 | <!-- number: measured.lib_text_title.g|0 -->121<!-- /number --> | 11 KB |
| `numerals` at `numeral-m`, 40 px | 16 | <!-- number: measured.lib_text_numeral_m.g|0 -->74<!-- /number --> | 4 KB |
| `numerals` at `numeral-l`, 72 px | 16 | <!-- number: measured.lib_text_numeral_l.g|0 -->79<!-- /number --> | 11 KB |
| `numerals` at `numeral-xl`, 104 px | 16 | <!-- number: measured.lib_text_numeral_xl.g|0 -->87<!-- /number --> | 20 KB |
| `numerals` at `numeral-2xl`, 208 px | 16 | <!-- number: measured.lib_text_numeral_2xl.g|0 -->130<!-- /number --> | 75 KB |
| `type` at `numeral-l`, 72 px | 95 | not measured again | 62 KB |
| `type` at `numeral-xl`, 104 px | 95 | about 21 s | 123 KB |
| `type` at `numeral-2xl`, 208 px | 95 | about 34 s | 480 KB |

- This cost is why the fonts are not in `crui/signal.hpp`. Include `crui/signal_type.hpp` in one file, and make each larger font once.
- `title` and `label` are capitals with wide spacing. The themes space the text of a button; for a style of your own, merge the token: `crui::style({.text_font = title}) | text.title`.
- A numeral style with all 95 characters takes six times the flash of `numerals`. Use `type` for it only when the reading has letters.
- `numeral-2xl` is 208 px. `type` makes it too, but 95 characters of that size take 480 KB of flash and 5.4 GB of memory in the compiler. Use `numerals` for it.

### Tell-tale lamps

The law defines the colour of some tell-tale lamps: direction indicators and lights on are green, the main beam is blue.
Signal has a colour for each, in each theme, and they are in a header of their own:

```cpp
#include <crui/signal_lamps.hpp>

constexpr auto indicator = crui::signal::lamps.dark.green;  // lamps.day.green, lamps.dark.blue, lamps.day.blue
```

- A lamp colour is never a value, a state or a control. Normal has no colour in Signal.
- The colours are in `include/crui/signal/lamps.json`, written from the design file by `tools/signal_tokens.py`: every colour named `lamp-...` goes there, and not into the files of the themes.
- The header costs about <!-- number: measured.derived.lamps_g|1 -->0.5<!-- /number --> G instructions of compile time in the file that includes it. `crui/signal.hpp` and `crui/signal_type.hpp` do not include it, so a program without tell-tales pays nothing.

### Motion

Signal's durations and easings are the same in every theme, and they are in a header of their own:

```cpp
#include <crui/signal_motion.hpp>

co_await crui::animate(view, {.value = {0, 100}}, crui::signal::motion.duration.settle, *crui::signal::motion.ease.out);
```

| Token | Value | For |
|---|---|---|
| `motion.duration.press` | 120 ms | the answer to a press |
| `motion.duration.enter` | 220 ms | a page, a panel or a value that comes into view |
| `motion.duration.settle` | 480 ms | a ring, a bar or a page that moves to its new place and comes to rest |
| `motion.ease.out` | `cubic-bezier(0.2, 0.7, 0.2, 1)` | what arrives: fast at first, then slowly to rest |
| `motion.ease.in_out` | `cubic-bezier(0.42, 0, 0.58, 1)` | what moves from one place on the screen to another |
| `motion.ease.back` | `cubic-bezier(0.34, 1.56, 0.64, 1)` | a small overshoot that comes back: a selection, a confirmed press |

- `ease.back` leaves [0, 1] in y, as an overshoot does. LVGL's curves take y from -32 up to 32.
- The tokens are in `include/crui/signal/motion.json`, written from the motion section of the design file by `tools/signal_tokens.py`: a token named `duration-...` or `ease-...` goes there, and not into the files of the themes.
- `crui/signal.hpp` reads the tokens, because its buttons take the press from them; this header names them.

### Gestures

Signal's gesture limits are LVGL's own defaults, in a header of their own, and a pointer takes them:

```cpp
#include <crui/signal_gesture.hpp>

crui::pointer mouse{display, crui::signal::gesture};
```

`gesture.swipe_distance` is 50 px, `gesture.swipe_speed` 3 px in each read of 33 ms, `gesture.scroll_limit` 10 px and `gesture.long_press` 400 ms. They are written from the gesture section of the design file into `include/crui/signal/gesture.json` by `tools/signal_tokens.py`. The design file is the repository's copy of Signal in Claude Design: the skill `skills/sync-signal` compares the two, and writes a change back only with the owner's yes. See [Swipes and holds](gestures.md).

## Make your own

A theme is one constant. It has a member for each kind of widget, and each member holds the styles a node of a tree can have: `style`, `style_pressed`, `style_indicator` and the rest.

<!-- snippet: examples/theme/main.cpp paper -->
```cpp
constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = crui::tokens<tokens_json>;

constexpr auto paper =
  crui::theme(
    {
      .arc = {
        .style           = {.arc_color = tok.color.rule, .arc_width = tok.stroke.ring},
        .style_indicator = {.arc_color = tok.color.accent, .arc_width = tok.stroke.ring},
        .style_knob      = {.bg_opa = tok.opacity.none},
      },
      .button = {
        .style = {
          .bg_color     = tok.color.accent,
          .pad_hor      = tok.space.button_x,
          .pad_ver      = tok.space.button_y,
          .radius       = tok.radius.button,
          .shadow_width = tok.space.none,
          .text_color   = tok.color.on_accent,
        },
        .style_pressed = {.bg_color = tok.color.ink},
      },
      .obj = {
        .style = {
          .bg_opa       = tok.opacity.none,
          .border_width = tok.space.none,
          .pad_all      = tok.space.edge,
          .pad_gap      = tok.space.gap,
          .text_color   = tok.color.ink,
        },
      },
      .screen = {
        .style = {.bg_color = tok.color.paper, .bg_opa = tok.opacity.opaque},
      },
    }
  );
```

The values are design tokens, as in every style. The token file of this example is [examples/theme/tokens.json](../examples/theme/tokens.json).

| Member | Styles |
|---|---|
| `screen` | A widget without a parent |
| `obj` | A plain box: `crui::box`, `crui::column`, `crui::row` |
| `arc`, `bar`, `button`, `label`, ... | The widget LVGL calls by that name |
| `toggle` | LVGL's switch: `switch` is a C++ keyword |

The members are in alphabetical order, as designated initializers need.

## Style a part in a state

A member styles one part or one state: `style_knob` is the knob, `style_pressed` is the widget while pressed.
For a part in a state, such as the knob while pressed, put a selector into `style` with `crui::on`.

```cpp
constexpr auto mine = crui::theme({
    .slider = {.style = crui::style({.bg_color = tok.color.rule})
                        | crui::on("knob", "pressed", {.bg_color = tok.color.accent})
                        | crui::on("indicator", "checked", {.bg_color = tok.color.ink})},
});
```

- The first name is a part: `main`, `scrollbar`, `indicator`, `knob`, `selected`, `items`, `cursor`.
- The second name is a state: `default`, `checked`, `focused`, `pressed`, `disabled` and the others of LVGL.
- With one name, `crui::on` styles a part in the default state, or a state of the main part.
- A wrong name stops the build, and the message lists the right ones.
- A selector goes in `style` only. It names its own part, so `style_knob` cannot hold one.
- A node of a tree takes selectors the same way: `.style = base | crui::on("knob", "pressed", {...})`.

The compiler makes a constant style of each selector, as it does for the rest of the theme.
A selector costs no heap, and equal selectors share one style.

### Signal and selectors

Signal's themes are one description in `crui/signal.hpp`, the function `themed`.
A part in a state goes into its `style` members the same way, with Signal's tokens.
A ring with a knob that lights up while it is dragged would read:

```cpp
.arc = {.style = crui::style({.arc_color = Tok.color.line}) | crui::on("knob", "pressed", {.bg_color = Tok.color.active})},
```

Both Signal headers build their themes from that one description, so a selector added there reaches `dark`, `day` and the themes with fonts.

## Give it to a display

A program names its themes once, and a display with no theme takes the first. This program has two:

<!-- snippet: examples/theme/main.cpp declared -->
```cpp
// The two looks: the compiler checks with each that every text can be read.
template <>
inline constexpr auto crui::display_themes<crui::override> =
  crui::themes_of<crui::signal::dark, paper>;
```

A display takes one of them as its last argument. This function draws the screen with any of them. A theme that the program does not name stops it when a tree is mounted, because the tree's text was checked on other colours:

<!-- snippet: examples/theme/main.cpp draw -->
```cpp
bool draw(crui::application& app, crui::theme_styles theme, const char* file) {
  crui::display display{app, frame, theme};
  auto root = crui::mount<ui>(display.screen());
  return root && crui::write_png(display.screen(), file);
}
```

<!-- snippet: examples/theme/main.cpp main -->
```cpp
int main() {
  crui::application app;
  if (!draw(app, crui::signal::dark, "theme_signal.png")) return 1;
  if (!draw(app, paper, "theme_paper.png")) return 2;
  return 0;
}
```

## A display that follows a state

A display can follow a state: the theme of its value is the display's theme, and setting the state restyles every widget in place. Signal has the state's enum, `crui::signal::mode`, with `day` and `dark`.

<!-- snippet: examples/theme_follow/main.cpp mode -->
```cpp
constinit crui::state mode{crui::signal::mode::day};
```

The program names both, so that the text of every tree is checked in each:

<!-- snippet: examples/theme_follow/main.cpp themes -->
```cpp
// The looks that the display changes between: the compiler checks with each that every text can be read.
template <>
inline constexpr auto crui::display_themes<crui::override> =
  crui::themes_of<crui::signal::day, crui::signal::dark>;
```

The themes are given to the display after it is made, in the order of the enumerators:

<!-- snippet: examples/theme_follow/main.cpp follow -->
```cpp
  display.follow(mode, {crui::signal::day, crui::signal::dark});  // day first, as the enum has it
```

A row of the Service screen flips it: the dropdown lists the enum and follows the state.

<!-- snippet: examples/theme_follow/main.cpp tree -->
```cpp
constexpr auto service = crui::column(
  {.size = {320 * px, 240 * px}}, crui::label({.text = "Service"}),
  crui::row(
    crui::label({.text = "Display"}), crui::dropdown({
                                        .options  = crui::options_of<crui::signal::mode>,
                                        .selected = crui::bind(mode),
                                        .size     = {130 * px, 48 * px},
                                      })
  ),
  crui::button({.id = "start"}, crui::label({.text = "Start"})),
  crui::arc({.id = "ring", .size = {80 * px, 80 * px}, .value = 60})
);
```

<!-- snippet: examples/theme_follow/main.cpp flip -->
```cpp
  mode = crui::signal::mode::dark;  // every widget of the display changes in place
```

- It changes what a **theme** gives: the screen, boxes, buttons, arcs, bars and the text they inherit. A node's own `.style`, with a token written in it, is constant and does not follow, and neither does a plain look: they stay as they are. Take the colors of a screen from the theme if the screen is to follow, or give its looks a token file for each mode with `crui::mode_look` ([Looks](looks.md#a-look-that-follows-the-mode)).
- The styles of the new theme take the place of the old ones where they stand in each widget's list, so a look or a node's style that was added after the theme still wins over it. Nothing is allocated or freed by a switch, in either direction, once LVGL has drawn the screen once (its own first change of a drawn screen makes a few things of its own).
- The themes must have one shape: the same widgets and parts in the same order. Themes made by one description, as Signal's `day` and `dark` are, have. Themes of another shape end the program in `follow` with a contract violation, since adding and removing styles would allocate and move the theme's styles after the others.
- The display restyles the active screen and LVGL's three layers. A screen that is not loaded keeps the theme it was made with until it is built again.
- A widget made after the switch gets the new theme. A `crui::group` removes all styles of its widget, the theme's too, and holds none; the widgets in it do.
- Call `follow` once, before the screens are built, as a theme given to the constructor is. A display that was made with a theme of the same shape follows from that theme.
- Themes with different fonts change the fonts too, and the layout follows. Signal's `day_with_type` and `dark_with_type` share theirs.

## What a theme costs

- **No heap.** The compiler works the theme out, and its styles are constants in read-only memory. LVGL keeps a pointer to each.
- **Compile time.** A file that makes a theme compiles about a second longer. `crui/signal.hpp` makes two themes: about two seconds. Include it in one file.

## Drop LVGL's own theme

LVGL builds its default theme when the first display is made. It takes 2532 bytes of heap on a Cortex-M4.
LVGL's simple and mono themes would take its place, so the option turns off all three.
A theme that sets every look you need makes them dead weight.
Turn it off in CMake, before CppReflectUI is added: `set(CPPREFLECTUI_NO_DEFAULT_THEME ON)`.
A widget then has only the look your theme gives it, and a display without a theme shows LVGL's bare styles.
Check each widget you use: a kind that your theme leaves out looks plain.
The option is off by default.

## Rules

- A theme is applied after LVGL's own theme. It only says what differs. Without LVGL's theme (see above) it is the whole look.
- A node still has the last word: its `.style` wins over the theme for the same part and state.
- A style for a state wins over one for the default state, wherever it comes from. A theme's `crui::on("knob", "pressed", ...)` beats a node's `.style_knob` while the knob is pressed. This is how LVGL picks a style.
- A shorthand (`pad_all`, `pad_hor`, `margin_ver`, `size`) is held as the properties it stands for. One rule decides when a style says a property twice, in a theme, in `crui::on`, in a node's `.style` and in a look alike: a long form (`pad_left`) beats a shorthand that covers it, and a narrower shorthand (`pad_hor`) beats a wider one (`pad_all`), in whatever order they are written.
- A widget gets the styles of its own kind only. A slider does not get those of `bar`.
- A member styles one part or one state. A part in a state is a selector in `style`: see above.
- A display takes its theme when it is made. It changes it only by following a state (above), to a theme of the same shape.
