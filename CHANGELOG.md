# Changelog

## Unreleased: 0.2.0

### lvgl26 is now CppReflectUI

The project has a new name, a home of its own, new build names, a new namespace and new header paths. A program changes its CMake lines, its includes and the namespace in its code. No old name is kept as an alias.

| Was | Is |
|---|---|
| lvgl26 | CppReflectUI |
| `github.com/filipsajdak/lvgl26` | `github.com/CppReflectUI/CppReflectUI` (GitHub redirects the old address) |
| `filipsajdak.github.io/lvgl26` | `cppreflectui.github.io` |
| CMake options `LVGL26_*` (`LVGL26_TTF`, `LVGL26_PNG`, ...) | `CPPREFLECTUI_*` (`CPPREFLECTUI_TTF`, `CPPREFLECTUI_PNG`, ...) |
| CMake functions `lvgl26_*()` (`lvgl26_settings`, `lvgl26_editor_support`, ...) | `cppreflectui_*()` |
| CMake targets `lvgl26::lvgl26`, `lvgl26::signal_type` | `cppreflectui::cppreflectui`, `cppreflectui::signal_type` |
| `FetchContent_Declare(lvgl26 ...)` | `FetchContent_Declare(cppreflectui ...)` |
| The settings file `lvgl26.json` and its schema `lvgl26-settings.schema.json` | `cppreflectui.json`, `cppreflectui-settings.schema.json` |
| The vendor key in token files, `$extensions` `io.github.filipsajdak.lvgl26` | `io.github.cppreflectui` |
| Signal's files in the build directory, `lvgl26/signal/day.json` | `cppreflectui/signal/day.json` |
| The Claude Code plugin `lvgl26@lvgl26` | `cppreflectui@cppreflectui` |
| The MCP server's default name `lvgl26` | `cppreflectui` |
| The namespace `lv::` (`lv::group`, `lv::state`, ...) | `crui::` (`crui::group`, `crui::state`, ...). LVGL's own `lv_` and `LV_` names are not touched |
| The headers `<lv/lv.hpp>`, `<lv/all.hpp>`, `<lv/list.hpp>`, ... | `<crui/crui.hpp>`, `<crui/all.hpp>`, `<crui/list.hpp>`, ... (the directory `include/lv` is now `include/crui`) |
| The prefix of the library's compile-time messages, `lv: ...` | `crui: ...` |

A token file of a project names the vendor key in its `$extensions`: replace `io.github.filipsajdak.lvgl26` with `io.github.cppreflectui`, or the reader does not see those entries. To move a program's code: replace `lv::` with `crui::` and `<lv/` with `<crui/`, and `<crui/lv.hpp>` with `<crui/crui.hpp>`; `perl -pi -e 's/\blv::/crui::/g; s#<lv/lv\.hpp>#<crui/crui.hpp>#g; s#<lv/#<crui/#g' <files>` does it.

## 0.1.0 - 2026-11-29 - public preview (released as lvgl26)

The first tagged version. Names and signatures can still change; tell us what gets in your way (see "Feedback" in the README).

### What you can build

- A screen as one constexpr tree in the call form, `lv::group({...}, child, child)`, with typed values (mp-units quantities, strong types), `lv::state`, `lv::computed` and `lv::bind`.
- Pages with `lv::shown`: transitions in both directions (the order of the state's values), a transition for each page, swipes (`lv::swiped`, `.on_swiped`) and a hold with progress (`lv::hold`).
- Looks from Design Tokens Format 2025.10 files: `lv::look`, `lv::mode_look` (Day/Dark), live theme switching (`display.follow`), token files that refer to another file (`lv::tokens_over`) and resolver documents (`lv::resolved_tokens`).
- Signal, a design system that comes with lvgl26: day and dark themes, typefaces, motion tokens, coherent press transitions.
- Fonts drawn by the compiler (`lv::font_of`, one font per file), icons (Phosphor, `lv::icon`), extra characters (`lv::ascii_plus`, `lv::latin1`), pictures and masks decoded by the compiler (`lv::image_of`, `lv::mask_file`), and animation of style values (`lv::animate` with `lv::in`).
- Tasks (`co_await` of clicks, time and animations), lists, repetition, run-time documents, and an agent kit.

### Examples

- The coffee machine tutorial: seven programs, from one screen to a project split into files with a Service page and a Day/Dark switch, each with pictures a test compares.
- 85 ported LVGL examples, two ports (a Qt Quick treadmill, a Slint printer), and two WebAssembly demos on the site (experimental).

### Small targets

- One `view.set<"value", "range">(...)` links only its setters; contracts stop the device for about 0.4 KB on a Cortex-M4; lvgl26 builds with `-flto`, without LVGL's flex, and without paths of the build machine in the firmware. The slice is within about 7 percent of plain C.

### Known limits

- GCC 16.2 or newer only (reflection). No precompiled headers (GCC bug 128909).
- Not yet: child node kinds such as tabs and menu pages, a page that follows the finger, the thermostat and media player ports. These are planned for 0.2.
