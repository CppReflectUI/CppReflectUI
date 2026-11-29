# Changelog

## 0.1.0 - public preview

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
