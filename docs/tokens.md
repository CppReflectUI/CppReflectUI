# Design tokens

Design tokens come from a Design Tokens Format file that the compiler reads, and a style takes them as typed constants.

Header: `<lv/lv.hpp>`, the core; `<lv/look.hpp>` for a look; `<lv/mode_look.hpp>` for a look that follows the mode; `<lv/resolver.hpp>` for a resolver document.

## Read a token file

```cpp
constexpr char tokens_json[] = {
#embed "tokens.json"
    , 0};
constexpr auto tok = lv::tokens<tokens_json>;

lv::box({.style = {.bg_color = tok.color.surface, .radius = tok.radius.card}})
```

- Each group of tokens becomes a struct, and each token a typed `lv::token<T>`.
- The types are colors, dimensions (spacing, radius, sizes), durations, numbers (opacity), font family and weight, and easing curves.
- The composite types are shadow, border, typography, transition and gradient.
- An alias is resolved by the compiler.
- A misspelled token, a broken alias and a value that cannot be read are compile errors.

The forms a token file is written in, and the tools that check and convert one, are in [Editor support](editor-support.md#design-token-files).

## Name the tokens of another file

A project's token file can name the tokens of another file instead of copying them: `"{color.surface}"` in the project's `tokens.json` is Signal's surface. `lv::tokens_over` reads the file over the files it refers to:

<!-- snippet: tests/tokens_over.cpp over -->
```cpp
constexpr char project_json[] = {
#embed "over_project.json"
    , 0};
constexpr char day_document[] = {
#embed "over_day.json"
    , 0};
constexpr char dark_document[] = {
#embed "over_dark.json"
    , 0};

constexpr auto day = lv::tokens_over<project_json, day_document>;
constexpr auto dark = lv::tokens_over<project_json, dark_document>;
```

- An alias is looked up in the project's file first, then in each file it refers to, in the order written. A group the project shares with the other file, such as `color`, hides none of the other file's tokens.
- An alias inside the other file is resolved the same way, so it may name the project's tokens.
- The struct holds the project's groups only. The other file's tokens are its own reading, such as `lv::signal::day_tokens`.
- Signal's files are `lv::signal::day_document` and `lv::signal::dark_document` (`<lv/signal.hpp>`).
- An alias that no file holds is a compile error that says how many files it searched.
- A token of the project at the path of a token of the other file wins for every alias. To make that a compile error that names both, forbid it in the [settings file](settings.md):

```json
{"allow": {"shadowed_tokens": false}}
```

One project file read over Signal's day file and over its dark file gives two readings of one shape, the two designs of a [look that follows the mode](looks.md#a-look-that-follows-the-mode):

<!-- snippet: tests/tokens_over.cpp modes -->
```cpp
template <>
inline constexpr lv::design_of<decltype(day)> lv::design<day_design>{.tokens = day};
template <>
inline constexpr lv::design_of<decltype(dark)> lv::design<dark_design>{.tokens = dark};
template <>
inline constexpr lv::mode_designs_of<day_design, dark_design> lv::mode_designs<lv::override>{};
```

Design tools read the pair through a resolver document of the Design Tokens Format 2025.10 beside the token file. It names the same files, the other file as a modifier with a context for each mode and the project as the last set, since a later file wins on the same path. `tools/check_tokens.py` checks it against the standard's schema, warns about a path that two of its files hold, and the editor stubs resolve the aliases through it:

```json
{
  "version": "2025.10",
  "modifiers": {"mode": {"contexts": {"day": [{"$ref": "signal/day.json"}], "dark": [{"$ref": "signal/dark.json"}]}, "default": "day"}},
  "sets": {"project": {"sources": [{"$ref": "tokens.json"}]}},
  "resolutionOrder": [{"$ref": "#/modifiers/mode"}, {"$ref": "#/sets/project"}]
}
```

The paths of a resolver are relative to it, so a project names Signal's files where its build finds CppReflectUI's headers.

## Read a resolver document

The compiler can read the resolver document itself, so the list of files is written once, in the form design tools read (`#include <lv/resolver.hpp>`). The program embeds the resolver and each file it names, gives the files by the paths the resolver writes, and chooses a context for each modifier by its name:

<!-- snippet: tests/resolved_tokens.cpp signal -->
```cpp
constexpr char tokens_json[] = {
#embed "signal_over.json"
    , 0};
constexpr char tokens_resolver_json[] = {
#embed "signal_over.resolver.json"
    , 0};

// The resolver names Signal's files as "cppreflectui/signal/day.json" and "cppreflectui/signal/dark.json".
constexpr lv::token_files signal_files{lv::token_file<"signal_over.json", tokens_json>, lv::signal::day_file,
                                       lv::signal::dark_file};

constexpr auto signal_day = lv::resolved_tokens<tokens_resolver_json, signal_files, {.mode = "day"}>;
constexpr auto signal_dark = lv::resolved_tokens<tokens_resolver_json, signal_files, {.mode = "dark"}>;
```

- The result is `lv::tokens_over` of the resolver's last file over the files before it, the later file looked in first: the resolver's rule that a later file wins on the same path. It has the type and the value `lv::tokens_over` gives for the same files.
- A modifier without a context in the braces takes the resolver's `default`. A context the modifier does not have, a missing context without a default, a file the resolver names that `lv::token_files` does not hold, and `"context"` written for `"contexts"` are compile errors that say what to write. A name in the braces that is no modifier of the resolver is GCC's own error: it cannot convert the braces to the resolver's inputs.
- A source of a set or a context is a file, `{"$ref": "tokens.json"}`; tokens written inside the resolver are not read yet. One reading holds at most five files: the project's and four it refers to.
- `lv::signal::day_file` and `lv::signal::dark_file` are Signal's files by the paths `cppreflectui/signal/day.json` and `cppreflectui/signal/dark.json`. CppReflectUI's CMake copies the two files to `cppreflectui/signal/` in the build directory of the project when it configures, whether CppReflectUI is fetched with FetchContent, added with `add_subdirectory`, or built on its own. A design tool opens the resolver with the copies beside it; `tools/check_tokens.py` and the editor stubs find Signal's files of the CppReflectUI checkout for a path under `cppreflectui/signal/`. CppReflectUI has no install rules yet: a project that uses an installed copy copies `include/lv/signal/day.json` and `dark.json` to the same place itself.

## Styles take tokens

A design value in a style must be a token: a color, a length, an opacity, a time, a number.

```cpp
.style = {.radius = tok.card.radius}                            // ok
.style = lv::style({...}) | tok.card.border | tok.card.shadow  // composite tokens merge with |
.style = {.radius = lv::raw(3 * px)}                           // a deliberate, searchable exception
.style = {.radius = 8 * px}                                    // error: it takes a design token
```

The last line stops the build:

<!-- message: style_needs_token -->
```text
error: static assertion failed: lv: wrong value for this property. It takes a design token (for example tok.space.md) or lv::raw(...), holding a length (120 * lv::px, 50 * lv::pct or lv::size_content). You gave lv::length. A bare value is no token: write lv::raw(...) around it, or take it from the token file.
```

Layout values, such as `.size`, `.range` and `.value`, and LVGL's names stay free.

To accept plain values in styles, change the project setting in the [settings file](settings.md):

```json
{"rules": {"raw_style_values": true}}
```

## Three tiers

Keep tokens in three tiers:

1. primitive values, such as `primitive.color.blue-500`;
2. semantic roles that alias them, such as `color.primary`;
3. component tokens that alias those, such as `card.radius`.

UI code uses the last two.

## Where a style lives

A style in a mounted tree is a constant `lv_style_t` in read-only memory. LVGL keeps a pointer to it.

A style for one part in one state, `lv::on("knob", "pressed", {...})`, is one more constant style. It costs no heap beyond LVGL's entry in the widget's list of styles. [Themes](themes.md#style-a-part-in-a-state) shows it, and [Looks](looks.md) builds such styles from groups of tokens.
