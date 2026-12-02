# Other back ends: the same API over a library other than LVGL

Written 2026-11-30, against `main` at `ba7904c1`, for the roadmap item "Other back ends" (`docs/roadmap.json`, size L).
Marks follow [README.md](README.md). Read [lvgl-safe.md](lvgl-safe.md) first: it is the one back end studied in depth.
No code was written and no library other than LVGL was tried.

The owner's idea (2026-11-30): keep CppReflectUI's API, so that a program's trees, states, tokens and checks stay as they are, and draw them with a UI library other than LVGL.
The question here is narrower: how much of CppReflectUI depends on LVGL, and what a second back end would have to bring.

## How much of the code calls LVGL

| Finding | Mark |
|---|---|
| 28 of the 81 headers in `include/crui/` and `include/crui/detail/` call an `lv_...()` function directly (a search for `lv_name(` in the source) | `measured` 2026-11-30 |
| The most calls: `display.hpp` 33, `shown.hpp` 30, `list.hpp` 28, `props.hpp` 26, `gesture.hpp` 24, `animate.hpp` 21, `state.hpp` 20, `task.hpp` 17 | `measured` 2026-11-30 |
| No direct call: `tokens.hpp`, `token_types.hpp`, `look.hpp`, `style.hpp`, `theme.hpp`, `units.hpp`, `match.hpp`, `json.hpp`, `font.hpp`, `image.hpp`, `options.hpp`, `repeat.hpp`, `config.hpp` | `measured` 2026-11-30 |

A header without a direct call can still depend on LVGL's types: `style.hpp` and `theme.hpp` build `lv_style_t` constants, and `font.hpp` and `image.hpp` write LVGL's font and image formats.
So the count above is a lower bound of the work, not a measure of it.

## What is generated from LVGL by reflection

These parts carry no hand-written list: they read LVGL's names.
A second library would need names a rule can read, or a hand-written table, which CLAUDE.md forbids for LVGL ("No handwritten per-property code").

| Part | What it reads | Where | Mark |
|---|---|---|---|
| The properties of a widget | Every function named `lv_<widget>_set_...` and `lv_obj_set_...` | `props.hpp`, `prefix = "lv_" + widget + "_set_"` | `source` |
| The handlers | Every enumerator `LV_EVENT_...` | `props.hpp`, `events.hpp` | `source` |
| The style properties | LVGL's style setters and the members of the style | `style.hpp` | `source` |
| Enumerators written as names in quotes | LVGL's enumerators | `detail/enum_names.hpp` | `source` |
| The unit of an angle | LVGL's doc comments, from headers that are embedded | `detail/angle_docs.hpp` | `source` |
| The search of the global namespace | Every declaration whose name starts with `lv_` | `detail/api.hpp` | `source` |

## What would carry over

| Part | Why | Mark |
|---|---|---|
| Design tokens, their reader and the resolver | They read Design Tokens Format files and give typed values; nothing in them names LVGL | `source`, `tokens.hpp`, `resolver.hpp` |
| Units and values | mp-units quantities and strict integers | `source`, `units.hpp`, `values.hpp` |
| `crui::match`, settings, the JSON reader | Plain C++ | `source` |
| The shape of a tree: nodes, ids, children, typed `get<"id">` | The compiler works these out before any widget exists | `source`, `tree.hpp` (its `build` calls LVGL) |
| The watcher list of a state | `detail::watch_node` is our own, and LVGL's subject exists only for `raw()` | `source`, CLAUDE.md |

What does not carry over as it is: mounting (it creates `lv_obj_t`), styles and themes (`lv_style_t`, LVGL's cascade), tasks (LVGL's timers), animation (`lv_anim_t`), input (LVGL's input devices), gestures, fonts and images (LVGL's formats), the display, and the agent kit's dump and screenshot.

## The shapes

These are reasoning from the findings above and from `lvgl-safe.md`, not findings.

| Shape | What it means | Cost |
|---|---|---|
| A back end that reads another C library by reflection, as today | The library's setters and events follow a naming rule that the reader can be told | High: every part of the second table above, again |
| A generator of code for the library | CppReflectUI works out the tree, layout, looks, fonts and images in the compiler and prints code or data that the library reads, as studied for LVGL Safe (shape (b) of `lvgl-safe.md`) | Medium for each library; the program's logic stays in the library's language |
| A layer between the API and LVGL | The headers call an interface that LVGL implements and other libraries may | It changes every header that calls LVGL, and costs a call where today the compiler sees LVGL's function |

LVGL Safe is the only second library studied ([lvgl-safe.md](lvgl-safe.md)): six widgets, absolute positions, no layout, and no licence text yet for a third party.

## Not known

- Which library a funder would want: none is named yet. The roadmap item waits for one.
- Whether a second library's API can be read by a rule, as LVGL's `lv_<widget>_set_<property>` can.
- The compile-time cost of a second reader, which every file that includes the core pays if it is not behind a template parameter.

## Decisions for the owner

1. The item stays on the roadmap as size L and is not started until a funder names a library. Recommended, since each shape above depends on the library.
2. A layer between the API and LVGL is not added before then: it would cost every program that uses LVGL alone, for a library nobody has asked for yet.
