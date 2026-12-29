# Editor support

CppReflectUI is C++26 with reflection, and only GCC 16 compiles it. clangd, the language server behind most editors, cannot parse it. One CMake line gives clangd stub headers to read instead: the same public API, written as plain C++.

With them your editor completes the members of `crui::arc({.`, shows what each one takes, and marks a wrong name in quotes while you type.

## Turn it on

Add one line to your `CMakeLists.txt`, after your targets:

```cmake
FetchContent_MakeAvailable(cppreflectui)

add_executable(app main.cpp)
target_link_libraries(app PRIVATE cppreflectui::cppreflectui)
cppreflectui_editor_support()
```

Then run CMake once, and restart clangd in your editor. You need Python 3 for CMake, and clangd 21 or newer for the editor. Versions 21 and 23 are tested. With clangd 19, a file that includes mp-units shows errors from mp-units.

The line does three things when CMake runs:

- It writes the stub headers into `cppreflectui-editor` in your build directory.
- It turns on `compile_commands.json`, which tells clangd how each file is compiled.
- It writes a file `.clangd` into your source directory, which tells clangd to read the stubs.

The `.clangd` holds paths of your machine. Add it to `.gitignore`.

GCC still builds your program from the real headers. The stubs are for the editor only, and nothing of them reaches the program.

## What works

| In the editor | Example |
|---|---|
| Completion of members | Type `crui::arc({.` and choose from `angles`, `range`, `value` and the rest |
| Documentation on hover | `.value` says what it takes, and that it sets `lv_arc_set_value` |
| A mark on a wrong name in quotes | `.align = "centre"` is marked at the name |
| A mark on an unknown member | `crui::label({.range = ...})`: a label has no range |
| A mark on a wrong value | `.width = 120` needs a unit |
| A mark on an unknown widget or id | `crui::widget<"spinbocks">`, `root->get<"speedometer">()` |
| Typed views | `root->get<"speedo">()` is a `crui::view<"arc">`, so `set({.` completes for an arc |
| Design tokens | `tok.color.` lists the tokens of your file, each with its value |
| Go to definition | It leads into the stub, which has the documentation, not into CppReflectUI's code |
| A missing header | `crui::list<track, 8>` without `<crui/list.hpp>`: `crui::list is in <crui/list.hpp>: add #include <crui/list.hpp>`. For `crui::scaled_font`, `crui::typeface` and `crui::pointer_feed`, the quick fix `Include <crui/scaled_font.hpp> for symbol crui::scaled_font`, once clangd has indexed CppReflectUI in the background ([Which header](which-header.md)) |

Measured once on one machine, with clangd 23 and the quick start. Opening the file takes about two seconds until its first check. A completion list takes a tenth of a second, and a hover a few milliseconds.

## What does not work yet

- **Completion inside quotes.** clangd offers nothing inside `"cen`. The hover on the member lists the names.
- **CppReflectUI's own error text.** The editor's message for a wrong name is Clang's: "call to consteval function ... is not a constant expression". GCC prints the full message, with the list of names, when you build.
- **Checks that need the values.** The editor does not see a missing arm of `crui::match`, an id that is used twice, or a number that does not fit. GCC does.
- **The setting `rules.raw_style_values`.** The editor marks a plain value in a style even when your project allows it.
- **CLion, Visual Studio and cpptools.** They do not use clangd by default. CLion 2026.2 says it reads reflection with GCC 16; that has not been tried with CppReflectUI.
- **Zed, Helix, Neovim and VS Code with the clangd extension** use clangd, so they read the `.clangd`. Only clangd itself is tested, not each editor.

An editor that shows no mark is no proof that the code compiles. The build is.

## Design token files

The members of `crui::tokens<...>` come from your token file, so the stubs have a struct for each file. CMake finds the files itself: every `.json` file under your source directory that is a design token file. It skips build directories and hidden directories.

A token file outside the source directory needs its name:

```cmake
cppreflectui_editor_support(TOKENS ${CMAKE_SOURCE_DIR}/../design/tokens.json)
```

A token of a length in pixels, a time, a number or a font weight holds its value in the stub too, so code that needs it while it compiles, such as `crui::frame<tok.size.width->raw(), tok.size.height->raw()>`, reads in the editor. A colour, a curve and the composite tokens hold no value there.

A look names a group of a token file: `crui::look<"tile-print">`. The stub of each token file lists its groups, so the editor marks a look that names none, where it is written. It does not check the entries of a group against the style properties, nor the path of `crui::look_of<"tile", Page>`, whose last name comes from an enumerator that Clang cannot read: GCC checks both when the program is built.

When you change a token file, the next build runs CMake again, and the editor sees the new tokens. A new token file needs one run of CMake by hand.

### Check a token file against the standard

Design tools open a token file only when it follows the Design Tokens Format 2025.10.
The repository checks every token file with the official JSON Schemas of that version: `python3 tools/check_tokens.py`.
It needs the Python package `jsonschema`, and it runs as the ctest test `tokens_check`.

`tools/token_exceptions.json` lists the files that do not conform, with a count for each kind of violation.
The check fails on a violation that the list lacks, and on a listed one that has gone, so the list shrinks as files convert.
A file may name the schema in its first member: `"$schema": "https://www.designtokens.org/schemas/2025.10/format.json"`.

### Convert a token file from the older forms

Before the Design Tokens Format 2025.10, a colour was written `"#3366ff"`, a length `"8px"` and a duration `"200ms"`.
The standard writes each as an object.
`crui::tokens` refuses the old forms with a message that names the token, the form it found and the form it wants.
Rewrite the file with the tool, which changes only those values and keeps the layout of the file:

```sh
python3 tools/dtcg_fix.py path/to/tokens.json
```

A colour becomes `{"hex": "#3366ff", "colorSpace": "srgb", "components": [0.2, 0.4, 1]}`, and `"8px"` becomes `{"value": 8, "unit": "px"}`.
A colour with an alpha, `"#3366ff80"`, gets an `"alpha"` member, and its token still sets the opacity of its property.
`--check` changes nothing and exits with 1 for a file that would change.
A bare number for a length, a percentage written as a dimension and a `"$type": "string"` have no form in the standard: the tool leaves them, and `tools/check_tokens.py` names them.

While a project converts, `rules.tokens_legacy_values` in the [settings](settings.md) makes `crui::tokens` read the old forms again.
It is in 0.1.0, 0.2.0 and 0.3.0, off by default, and a later release removes it.

## If you have a `.clangd` already

CMake never changes a `.clangd` that exists. It writes what CppReflectUI needs into `cppreflectui-editor/clangd.example` in your build directory, and says so. Copy the `CompileFlags` part into your file.

## Check that it works

Ask clangd to read a file the way your editor does:

```sh
clangd --check=main.cpp
```

The last line must say `All checks completed, 0 errors`. Then write `.align = "centre"` somewhere and run it again: clangd must name that line.

If every `crui::` name is marked as an error, clangd reads the real headers. Check that `.clangd` is in the directory you opened, that it names your build directory, and that CMake has run.

## How it works

- A reference file holds what reflection finds in LVGL: the widgets, their properties, the names of each enum. `tools/editor/generate.py` writes the stub structs from it. There is one file for each LVGL version that CppReflectUI builds with.
- The rest of the API is written by hand, in `tools/editor/stubs`. Tests keep it in step with the real headers.
- The `.clangd` gives clangd a file overlay. It leads `<crui/...>` to the stubs, and each token file to a small marker that names its struct.
- The `.clangd` also removes the options that only GCC knows, such as `-freflection`.
