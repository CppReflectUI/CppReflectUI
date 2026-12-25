# Design rules the compiler enforces in a program: text contrast, touch size and glyphs

Status: built, in `include/crui/detail/contrast.hpp`; the page for users is [Text that can be read](../contrast.md). Written 2026-12-23. Marks: `measured` is a run on a Mac with GCC 16.2, `summary` is a web page read through a search, `source` is read in this repository, LVGL or a standard, `reasoned` has no run behind it. "The prototype" is the walk of the first measurement, before the feature was built.

## The owner's decisions, 2026-12-23

1. The rule is on for every program. The settings key `rules.unreadable_text` turns it off.
2. A pair that the compiler cannot judge is an error until the code says something about it. Nothing is skipped without a word: what the rule does not cover is written on the page for users.
3. The limits are those of WCAG 2.2: 4.5 to 1 for a text ([1.4.3](https://www.w3.org/WAI/WCAG22/Understanding/contrast-minimum.html), `summary` 2026-12-23), with no exception for a large text, and 3 to 1 for an icon ([1.4.11](https://www.w3.org/WAI/WCAG22/Understanding/non-text-contrast.html) and its technique [G207](https://www.w3.org/WAI/WCAG22/Techniques/general/G207.html), `summary` 2026-12-23). Both leave out an inactive control.
4. The library starts LVGL's own theme with a darker blue, `#1565c0`: white on it is 5.7 at rest and 5.2 pressed.
5. A program that names no theme is judged on LVGL's look, and nothing says so. A contract of the mount stops a tree that was judged with a theme the display does not have.
6. Text placed over a sibling needs a statement. As built, a sibling with a known plain ground is judged on that ground, and only one whose ground is not known needs the statement.
7. Checked and pressed at once is judged.

Touch size and glyphs are built too ([Touch size](#touch-size), [Glyphs](#glyphs)). Text that fits and navigation come later.

## What a user writes

**A small program with LVGL's own look writes nothing.** The library knows LVGL's colours.

**A program with a theme names it once, where every file sees it** (its design header, or the one file it has). The display then takes it from there, so the line moves and is not added:

```text
template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark>;

crui::display display{app, frame};
```

A program whose display follows a mode names every theme, in the order of the enum: `crui::themes_of<crui::signal::day, crui::signal::dark>`. Each tree is then checked in each.

**A widget the compiler cannot judge says what it lies on**, as a part of its style, for itself and for what it holds:

```text
.style = crui::look<"map-credit"> | crui::text_ground(tok.color.ground)                   // a colour
.style = crui::look<"map-credit"> | crui::text_ground(tok.color.ground, tok.color.surface)  // darkest, lightest
.style = crui::look<"caption"> | crui::contrast_unchecked<"the user picks the photo">
```

A stated ground is checked: the text must be darker or lighter than the whole range, with the ratio at its nearer end.

Two of the errors (`measured`):

- `crui: the label 'ROLL' cannot be read while the button is pressed: #dcdcdc on #b6dc32 is a contrast of 1.1, and text needs 4.5 (WCAG 2.2). Give the button another text_color or bg_color for the state pressed.`
- `crui: the compiler cannot tell whether the arclabel '© OpenStreetMap' can be read: a picture may lie under it. Say what the text lies on: .style = ... | crui::text_ground(tok.color.scrim), or its darkest and lightest colour: crui::text_ground(tok.color.night, tok.color.dusk). If nothing can be said, say why: crui::contrast_unchecked<"the user picks the photo">.`

## How a tree learns the theme

The display gets its theme at run time, and a tree is often in another file. Four ways:

| Way | Lines a user writes | What can go wrong | Verdict |
|---|---|---|---|
| **A. Declared once in C++**, `crui::display_themes<crui::override>`, the form of `crui::design` and `crui::cfg` | none with LVGL's look, one with a theme, and the display's argument goes | A file that does not include the design header is judged on LVGL's look and compiles; a contract at the mount (below) finds it at run time | **chosen** |
| B. In the settings file | one key | The file is JSON: it can hold colours, which then exist twice, or the name of a C++ object, which the library would have to include for every file | no |
| C. At each mount and each `crui::page_of` | one for each page, 20 in the watch | A page can name another theme than the display has | no |
| D. A separate check of the program, run by the build as `cmake/check_fonts.cmake` is | as A | The trees are in anonymous namespaces over many files, so the check compiles each file a second time (about +100 percent of a page, `reasoned`), and the error comes late | only if the walk had been dear |

Way A as built: `mount` has a contract, `was_checked_with_the_look_of`, that the display holds one of the themes the tree was judged with. The prototype also had a lookup at compile time in the constructor of `crui::display`. It was left out: a program that chooses its theme at run time, as `examples/theme` does, cannot use it, and the contract finds the same mistake at the first mount. A display with no theme argument starts with the first theme the program names.

LVGL's own look is a table of numbers in the library, made by running LVGL, and the test `lvgl_look` compares it with a running LVGL on both versions. It also lies under Signal: a kind of widget that Signal does not style keeps LVGL's colours, and LVGL darkens a pressed button and all it holds by 35 of 255 (`source`, `measured`).

A file that does not see Signal's theme today would pay 50.2 G instructions to see it: a file with only the core goes from 10.3 G to 60.5 G (`measured`). The watch and the coffee machine see it in every page already, through their design header. For another file it would pay only if its program names Signal, whose header it then needs anyway.

## Where it fires

In `crui::mounted<Tree>` and in `crui::page_of<Tree>`, as a `static_assert`, so once for each page and where the page is written. The arms of `crui::shown` in the same file, also of a `crui::navigator`, are walked inside their place, and are then built through a door that does not judge them a second time (`detail::arm_page`). A tree of a part library is checked where a program mounts it, with that program's theme, because only the program knows the theme. A page of another file is judged on the screen's ground, and the check of the node that shows it asserts that the node stands on that ground.

## What the walk does

It goes down the tree once and carries the ground, the text colour and the doubt. At each widget it lays the theme, the style and the look over that, for the default state and for each state that a style names. It compares where text is drawn.

- A child of a pressed or checked widget is judged in that state, with the ground the state gives. This is what finds the defect of the watch.
- A widget with `.state_trickle` hands its state down, so its children are judged in their own style for that state.
- LVGL gives a pressed button a `recolor` of 35 of 255, not a colour filter: it darkens the button and all it holds (`source`, v9.6.0). `.recolor_opa = 0` takes it away, and `examples/looks` does so, because its design has a pressed colour of its own.
- The parts of a widget that hold text are read too: the selected row of a roller, the list that a dropdown opens, the mark of a checkbox, a placeholder, the character under a cursor.
- A widget that is hidden by the same state that turned the ground (`.checked` and `.hidden` bound to one state) is not judged there. So the torch needs no statement.
- Text beside another widget in a row or a column does not lie on it. With no layout between them it may: the text is then judged on the plain ground of that widget too, and is an error until stated when that ground is not known, as a picture's.
- A slider, a bar and a switch draw an indicator under what they hold, and it moves with the value: a text in one is an error until stated. This was found on a picture, not by the walk: the captions of LVGL's own slider examples stand on the indicator at 3.4 to 1 with LVGL's blue (#013992 on #2196f3) and at 1.8 with the darker one (on #1565c0) (`measured` 2026-12-24, the darkest pixel of the caption in `site/media/lvgl-slider_modes.png` before and after the change). The six ports set no colours of their own, because a test compares them with the C original, and say so: they are drawn in the darker theme that `crui::display` starts.
- A state that a widget cannot have (checked, without `.checked` or `.checkable`) is left out. Disabled text is exempt in WCAG and is not judged.
- An icon needs 3 to 1.

## Agreement with the pixels

The scenario of the fix for the pressed button measures the drawn pixels: 17.3 to 1 at rest and 12.8 to 1 under the finger. The walk, on the same page with the fix's token file, gives 17.1 (#0a0a0c on #d4ff3a) and 12.6 (#08080a on #b6dc32) (`measured`). The difference is the frame's format: with the two colours rounded to RGB565 first, and then darkened, the same arithmetic gives 17.38 and 12.85, and the scenario cuts to tenths. So the two agree to the last digit once the format is counted, and a pair that passes by less than about 0.3 may fail on a 16-bit panel. With the fix's token file the five pages that failed pass, and without it they fail.

## What it found

The prototype, before anything was fixed:

Each tree of every file, with the theme its program uses (`measured`). "Undecided" is what needs a statement.

| | Files | Pairs that pass | Fail | Undecided | Undecided in the first probe |
|---|---|---|---|---|---|
| Watch | 22 | 345 | 7 | 1 | 26 |
| `examples/` | 111 | 425 | 81 | 7 | 223 |

- **The watch needs one line for its theme and one statement**, the map's credit: with `crui::text_ground(tok.color.map_ground)`, the ground of the rim piece under it, it passes (`measured`). The 7 failures are one defect, the text of a pressed filled button, on five pages: the one token of the open fix clears all of them.
- **The examples need eight lines for a theme, and five statements**: the caption of `images`, `images_split` and `pixels`, and two buttons on a gradient in `lvgl/get_started/styles.cpp` (four of the seven, two states each). In seven of them the line replaces the argument of the display. `examples/theme` hands its display a theme that a function gets at run time, which a compile-time lookup cannot take: such a program declares both themes, and the lookup is a contract there.
- **20 example files fail.** 14 of them only because LVGL's own button is white on #2196f3, 3.1 to 1, and 2.9 pressed. The others, read from the walk and not yet seen on pixels: a selected tile of `coffee/5-design` under the finger (1.1), a row of `lists` under the finger (4.1 and 4.3), and four of `lvgl/widgets` (two of them miss by 0.1 and 0.2).

The counts are pairs of a text and a state, not widgets, and a tree shown inside another is counted in both.

## What it costs

Instructions of one compile in G, `main` against this branch, the lower of 3 runs each, taken in turn (`measured` 2026-12-23, Mac, `tools/compile_report.py` with the garbage collector of GCC off, because its moments move a run by more than the rule does). One figure still moves by about 0.15 percent from one set of runs to the next.

The probes that the nightly run judges:

| File | `main` | With the rule | Change |
|---|---|---|---|
| `tools/probes/include_lv.cpp` | 10.26 | 9.17 | -10.65 % |
| `tools/probes/one_label.cpp` | 35.61 | 34.76 | -2.38 % |
| `tools/probes/ten_kinds.cpp` | 85.36 | 84.87 | -0.57 % |
| `tests/large_tree.cpp` | 71.01 | 70.41 | -0.84 % |
| `examples/quick_start/main.cpp` | 107.32 | 107.73 | +0.38 % |
| `tests/signal.cpp` | 59.00 | 57.89 | -1.88 % |
| `tests/theme.cpp` | 74.55 | 73.45 | -1.48 % |
| `examples/fonts/main.cpp` | 169.69 | 169.55 | -0.09 % |
| `examples/fonts_split/main.cpp` | 46.86 | 46.69 | -0.37 % |
| `examples/fonts_split/font_text_title.cpp` | 75.73 | 75.39 | -0.45 % |
| `tests/signal_linked.cpp` | 88.77 | 88.78 | +0.02 % |
| `tests/animate_style.cpp` | 52.95 | 51.95 | -1.88 % |
| `tests/animate.cpp` | 140.06 | 138.95 | -0.79 % |
| `examples/ports/slint/printer/print_page.cpp` | 322.14 | 320.28 | -0.58 % |
| `tools/probes/look_percent.cpp` | 113.24 | 113.40 | +0.14 % |

Files with more texts, which no run judges:

| File | `main` | With the rule | Change |
|---|---|---|---|
| `examples/watch/screens/face.cpp` | 146.71 | 146.78 | +0.05 % |
| `examples/watch/screens/map.cpp` | 177.09 | 177.90 | +0.46 % |
| `examples/watch/screens/launcher.cpp` | 186.05 | 187.04 | +0.53 % |
| `examples/coffee/7-service/screens/service.cpp` | 196.00 | 198.26 | +1.15 % |
| `examples/coffee/5-design/main.cpp` | 338.99 | 342.89 | +1.15 % |
| `examples/navigation/main.cpp` | 49.03 | 49.03 | +0.01 % |

- The change is the sum of two. The core reads `<memory>` and `<functional>` no longer, which saves about 1.1 G in a file that gets them from nowhere else, and pays for the rule in small files. In a file of a program that includes them anyway only the rule is left.
- The two files of the coffee machine are above 1.0 percent. Their fix is a part of it: the look of a selected tile has a layer for the finger now, and `main` with that token file alone is +0.3 percent. The rule itself is +0.8 percent there.
- The cost is in making the walk for each type of node, not in running it: with the walk made and not run, `service.cpp` gains 0.1 G of the 1.5 G that turning the rule off gains (`measured`).

The first probe of the rule cost +8 percent on a watch page and +117 percent on `large_tree`. What brought it down:

- The nine style members are named, not found by reflection among about 140, and a theme is read once for each kind of widget.
- A subtree without text is not walked, and a pair that passes builds no text.
- A widget whose own ground covers all under it is walked once, not again for each colour a sibling may put under it (`hides_all`): 2.3 G to 0.2 G in `large_tree`.
- A `std::vector` of a type that depends on no template parameter is instantiated in every file that reads the header, which was +1.1 percent of a file with the core alone. Its name goes through a template parameter (`when_used`).
- What is left in a file that mounts nothing is the reading of about 1100 lines.

## What it does not prove

The page for users lists it: [What it does not check](../contrast.md#what-it-does-not-check). Two points are the ones to come back to. A stated ground is believed, not checked. And `view.set`, tables, keyboards and transitions are out of the walk's sight, so a scenario that measures drawn pixels stays the check for them.

## Touch size

Built 2026-12-24, in `include/crui/detail/touch_size.hpp`; the page for users is [Large enough for a finger](../touch-size.md). The owner decided for every rule of this kind: on for every program, an error until stated where the compiler cannot tell, a settings key that turns it off (`rules.small_touch_targets`). The rest is a decision of the design, with its reason:

- **The target is 48 px, and the program names its own.** Material's 48 dp is about 9 mm, and Signal's rule is 48 px and 9 mm ([device-ui.md](device-ui.md#touch-targets)). The compiler knows no millimetres, so `crui::touch_target` is specialized with a token where the panel is denser: 94 px on the watch. WCAG's 24 px (2.5.8) is the floor of a web page used with a mouse too, and was not taken.
- **What takes a press** is the ten kinds that a press moves, and any widget with `.checkable` or a handler of a press. Keyboards, button matrices, calendars, tables, lists and tab views are pressed in parts that no property sizes, so they are on the page's list of what is not checked.
- **`.ext_click_area` counts**, because LVGL gives the press to the widget there (`source`, `lv_obj_get_click_area`). It is the one fix that moves no pixel.
- **A bound may be too low and never too high.** The least length of a side is worked out from the numbers that LVGL would read, in its order: the class, the theme, the look, the style, the widget's own properties. A padding or a border that is not known counts as the largest that LVGL's own theme gives. `tests/touch_size.cpp` mounts each case on a running LVGL and compares the area with the bound, on a small and on a large display.
- **The statement is `crui::touch_unchecked<"why">`**, a layer of the style with a selector that no widget has, as the statements of the contrast are. It holds for the widget and for all in it.
- **A walk of its own.** The contrast walks down with a ground and skips a subtree without text; this one walks down with the room that a parent leaves and skips a subtree without a widget that is pressed. One walk with both would visit what each may skip, once for each state and ground, for a size that has neither. The two share the list of children, the themes and the way a widget is named.

### What it found

Each tree of the files that hold a widget that takes a press, before anything was fixed (`measured` 2026-12-24). "Undecided" is what needs a size or a statement.

| | Files | With a finding | Too small | Undecided |
|---|---|---|---|---|
| Watch, at 94 px, but for the keys and the face, which were changed first | 33 | 3 | 0 | 3 |
| `examples/`, without the ports | 95 | 21 | 7 | 46 |
| Ports of LVGL's examples | 85 | 42 | 23 | 41 |
| Ports of Slint's and Qt's examples | 13 | 10 | 28 | 1 |

- **The watch is large enough but for its keys.** The keys of the calculator and of the password are 70 px, 6.7 mm, below its own 94 px, and carry a stated reason. The weather on the face and the time of the alarm took their width from what they hold and got a least one, with no pixel changed. The rows of the messages and of the networks were 79 px high (`measured`), below the 94 px that the design asks for, and are 94 px now.
- **LVGL's stock widgets are lower than 48 px**: a slider is 13 px high and takes a finger 7 px around it, a switch is 30 px high. A button is as large as its text, so it is always undecided. The ports are compared with their originals and say so, with one constant for all of them.
- Signal's button is 48 px high and wide enough by its padding, so a program in Signal needs a word only for a slider and for a dropdown.

### What touch size costs

Instructions of one compile in G, `main` against this branch, measured as in [What it costs](#what-it-costs) (`measured` 2026-12-24).

| File | `main` | With the rule | Change |
|---|---|---|---|
| `tests/include_only.cpp` | 8.37 | 8.40 | +0.32 % |
| `tests/large_tree.cpp` | 69.54 | 69.83 | +0.41 % |
| `examples/quick_start/main.cpp` | 105.89 | 106.11 | +0.21 % |
| `examples/watch/screens/sums.cpp` | 156.15 | 156.14 | -0.01 % |
| `examples/coffee/7-service/screens/service.cpp` | 195.62 | 197.26 | +0.84 % |
| `examples/coffee/5-design/main.cpp` | 338.72 | 340.57 | +0.55 % |

A file that mounts nothing pays for the reading of about 570 lines, 0.03 G.

The walk of the rule in `tests/large_tree.cpp`, 18 buttons among 112 widgets, is 0.11 G, +0.16 percent; the rest is the least size that its buttons now have in their style. Written as a property, `.ext_click_area`, the same fix cost +1.2 percent there: each property of a node of the tree makes a setter of its own, and a style is one constant. So a least size belongs in a look.

## Glyphs

Built 2026-12-25, in `include/crui/detail/glyphs.hpp`; the page for users is [Text that its font can draw](../glyphs.md). A small Polish letter in the agenda of the watch was an empty box for weeks: the fonts drew the capitals only. `crui::undrawn_text` finds that in a scenario that reaches the screen; this rule finds it in every fixed text, reached or not. The owner's decisions for every rule of this kind hold: on for every program, an error until stated where the compiler cannot tell, a settings key that turns it off (`rules.undrawn_text`). The rest is a decision of the design, with its reason:

- **The typography token says what a font holds**, in `$extensions` under `io.github.cppreflectui`: `characters`, `extra_characters` or `icons`. The watch and the coffee machine name each font (`crui::font_of`) and draw it in another file, so the set has to stand where both files read it. The token file is that place already, for the size and the weight. The alternative, a specialization beside `crui::design`, was a second list by hand of the same names.
- **The file that draws the font reads the token**, and a typeface that names other characters there is an error. Two places for one set is how the watch's letters were lost.
- **An address finds its name by a friend function.** A style keeps the address of a font and no name. `crui::font_of<"text.title">` instantiates a class whose friend function maps the address to the token (`names_font`), and the walk asks for that function. GCC 16.2 accepts it without a warning, also under the sanitizers (`measured`). A font that no name was given for has no such function, so it counts as unknown and stops the build: the way it can fail is loud.
- **LVGL's Montserrat is known by a table.** Nearly every small program draws with it, and an error for each would teach people to turn the rule off. The 21 sizes of v9.6.1 hold the same 157 characters (`measured`); the font is recognised by the compiler's own text for its address, and any other name counts as unknown. `tests/glyphs.cpp` compares the table with the LVGL that runs, on both versions.
- **A font of this file is read from its character map**, and its fallbacks are followed as LVGL follows them.
- **`crui::font_holds` is believed, and only where nothing is known.** It cannot make a known font larger. `crui::glyphs_unchecked<"why">` is the way out, with a reason. Both are layers of the style with a selector that no widget has, as the statements of the contrast are.
- **Of a number that follows a state the digits are known**, and the words of its format. The minus is not looked up: whether a state can be negative is not in its type.
- **LVGL's own symbols are not judged**: the arrow of a dropdown and the tick of a checkbox are no text of the program. Signal's fonts have no arrow, which was known before (`signal_type.hpp`), and judging it would refuse every dropdown in Signal with nothing for its user to do. It stays on the page's list of what is not checked; the fix is a glyph in Signal's fonts.
- **A walk of its own**, as the touch size has: it carries one font downward, which takes far less than the scene of the contrast.
- **The oracle is LVGL.** The test asks `lv_font_get_glyph_dsc` and the rule about the same 3,152 code points (U+0001 to U+0250, U+2000 to U+20FF, U+EFFF to U+F8FE) for eight fonts: LVGL's, three drawn in the file, three named, one that falls back.

### What the glyph rule found

The first build of the repository with the rule on, 2026-12-25 (`measured`):

| Where | What | What was done |
|---|---|---|
| `examples/lvgl/widgets/textarea_placeholder.cpp` | the hint "Search…" ends in U+2026, which LVGL's Montserrat does not have: an empty box, hidden because the field has a text | "Search...", as LVGL's own example has it |
| `examples/scaled_font/main.cpp`, `examples/lvgl/widgets/roller_styling.cpp`, the icons of the watch's launcher | a font the compiler does not know: drawn on the device, made in C, drawn in another file as a range of sizes | `crui::font_holds(...)` |
| 75 files `font_*.cpp` of the coffee machine, the watch and `fonts_split` | a set of characters that only the file of the font knew | the set stands on the token |
| Signal's four numeral fonts | digits only, known to one file each | `characters` on the tokens, written by `tools/signal_tokens.py` |
| `tests/editor/api_uses.cpp` | "Speed" and "120 km/h" in fonts of digits only, and a font of the device | the fonts hold the letters, and `crui::font_holds` |
| `tests/icons.cpp` | two icons in Montserrat, which has none of them; the test reads the texts and draws nothing | `crui::glyphs_unchecked` with that reason |
| `tests/scaled_font.cpp`, `tests/sized_font.cpp` | fonts the compiler does not know | `crui::font_holds(...)` |
| `tests/look.cpp` | "text" in `text.small`, whose sixteen characters moved from `tests/fonts_split_small.cpp` to the shared token file | the text is "abc" |

The fixed texts of the watch and of the coffee machine were whole: the scenario of the undrawn text had found their missing letters before.

### What the glyph rule costs

Instructions of `cc1plus` on a Mac, three runs each of main and of the change by turns, 2026-12-25 (`measured`):

| File | main, G instructions: min (median) | with the rule | Change of the min (median) |
|---|---|---|---|
| `tests/include_only.cpp`, seven runs | 8.975 (8.977) | 9.035 (9.051) | +0.67 % (+0.82 %) |
| `tests/large_tree.cpp` | 72.949 (73.087) | 72.819 (72.853) | -0.18 % (-0.32 %) |
| `examples/quick_start/main.cpp` | 113.698 (113.714) | 113.891 (113.911) | +0.17 % (+0.17 %) |
| `examples/watch/screens/face.cpp` | 178.420 (178.530) | 178.212 (178.235) | -0.12 % (-0.17 %) |
| `examples/coffee/7-service/screens/service.cpp` | 209.800 (209.815) | 208.589 (208.592) | -0.58 % (-0.58 %) |

The rule alone cost 1.5 percent of the watch's face at first. The JSON reader read the text of every member twice, once to give it and once to find the next, and a token file is read several times over; reading it once took off 2.9 G of 178.8 G, more than the rule costs. Of what the rule costs in that file most is the reading of what each named font holds. A file that shows no text pays 0.07 G for the header.

The program does not change: `quick_start`, the watch's face and the coffee machine's service page have objects of the same size in every section at `-Os`, with the rule and without (`measured`).
