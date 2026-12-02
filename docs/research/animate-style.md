# crui::animate for style properties: design

Status: decided by the owner (2026-11-26/27, in the brief of the team lead); this page settles how it is built and lists what is still open. Marks: `source` is read in this repository, `reasoned` is mine.

## What is asked

1. The call of today moves local style properties of the main part too: `co_await crui::animate(view, {.opa = {0, 255}, .translate_y = {0 * px, -24 * px}}, time, ease)`. Reflection lists the style properties that take one number, as it does for widget setters. Types, ends and units stay checked.
2. A part and a state are written with a wrapper that reads like `crui::on`: `co_await crui::animate(crui::in<"indicator", "pressed">(view), {.opa = {...}}, 200 * ms)`. The signature of `crui::animate` stays; `crui::in<...>(view)` always means style properties.
3. A name that is a widget setter and a style property (`width`, `height`, `x`, `y`, `size`, `align`): `.width` in a plain call stays the widget setter. The style form is reached only through `crui::in`.
4. Both ends keep the property's type (`crui::opa`, `crui::length`, `crui::angle`). When the task is cancelled or loses in `crui::first`, the animation is deleted and the value stays.

## How LVGL animates a local style value

- A local style value is set by `lv_obj_set_style_<name>(obj, value, selector)`, where the selector is a part and a state or-ed (`LV_PART_INDICATOR | LV_STATE_PRESSED`). `crui::style` already holds these setters, found by reflection (`style_setters<D>`, `include/crui/style.hpp`), and `crui::on` turns two names into a selector (`part_named`, `state_named`, `part_or_state_named`). `source`
- `lv_anim_t` calls `exec_cb(var, value)` with the widget as `var` and a number: no selector. So the selector is a template argument of the step function, `style_step<Setter, Selector>`, as `animation_step<Setter>` is for a widget setter. `reasoned`
- LVGL identifies a running animation by `var` and `exec_cb`, and a new one deletes the old (`animation_source`'s comment). With one instantiation of the step for each setter and selector, two animations of one property in two parts or two states run side by side, and two of one property in one selector replace each other: what a user expects. The plain `{.opa = ...}` and `crui::in<"main">(view)` are one instantiation (the selector 0), so they replace each other. `reasoned`
- The first step sets `from` at once, as for a widget setter (`animation_source::arm`). A property with no local value yet therefore starts from `from`, not from the value that the theme or a look gives; the animation does not read the current value. `reasoned`
- The local value stays at `to` when the animation ends and at the last value when it is deleted. A local value beats every added style (a theme, `start_style`, a look, `.style`), so after the first animation of a property nothing but another local value changes it. This is how a widget's own setter works too, and no API removes a local value here. `source` for the order of precedence (LVGL's style rule, `docs/research/lvgl-upstream.md`)

## The API

```cpp
co_await crui::animate(label, {.opa = {0, 255}}, 220 * crui::ms, crui::ease::out_quad);                  // main part
co_await crui::animate(crui::in<"indicator">(arc), {.arc_width = {2 * px, 8 * px}}, 120 * crui::ms);     // a part
co_await crui::animate(crui::in<"pressed">(button), {.transform_scale = {256, 280}}, 120 * crui::ms);    // a state of main
co_await crui::animate(crui::in<"knob", "pressed">(slider), {.opa = {0, 255}}, 200 * crui::ms);         // both
```

- `crui::in<Names...>(view)` is a `crui::styled_view<W, Selector>` (the view and a selector). One name is a part or a state, as in `crui::on("knob", ...)` and `crui::on("pressed", ...)`; two are the part and then the state. The messages are those of `crui::on`, with `crui::in` in place of `crui::on` in the hint. `reasoned`
- Plain call: `animatable<W>`, the struct of `crui::animate`, gains the style properties after the widget's own: a member of the style struct that takes one number and has no widget setter of that name. A name that is both stays the widget setter. `crui::animatable_style`, a second struct without the widget members, is what `crui::in` takes: every style property that takes one number, `width` and `height` included.
- The numbers that a style property takes: `crui::opa`, `crui::length`, an angle (`crui::angle` or `crui::decidegrees`), a whole number. A color, a font, an enum, a bool or a pointer is not a number: no member, and the usual message of a member that does not exist. Shorthands (`pad_all`, `margin_hor`) are setters of one number and are listed; they set several properties, so animating one of them and one of its parts at once makes them fight. The docs say so.
- Both ends are checked as for widget setters (`can_run_between`): lengths in one scale, a whole number in range of 32 bits.
- `co_await` gives true when the animation ran to its end and false when another took over, and a stopped wait ends in the next turn of the loop: as it does.

## Cost

- The scan of the style struct is behind a template parameter, as `animatable_of<W, D>` is for the setters (`GCC 16.2 runs a call with constant arguments in a function that is no template where the header is read`, CLAUDE.md). A file that does not call `crui::animate` pays nothing.
- A file that animates pays for one more scan of the 139 style members and for the instantiations of its calls. It is measured by a new probe, `animate_style` (a file that animates one widget property and one style property), and the other probes must not move. The compile-cost table is in the PR.
- `crui::include_only` budget: `animate.hpp` is not part of `<crui/crui.hpp>`; the budget does not change.

## Open (asked of the team lead)

1. Does `crui::in` take one name as `crui::on` does (`crui::in<"indicator">(view)`, `crui::in<"pressed">(view)`), or always part then state?
2. Does the plain call carry the style properties inside `crui::animatable<W>` (what I propose), or is the plain call a second struct, so that `crui::animatable<W>` keeps listing the widget's setters only?
3. Confirm that no way to remove the local value afterwards is wanted now (the value stays, as the brief says for cancel).
