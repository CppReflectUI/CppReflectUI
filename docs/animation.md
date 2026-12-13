# Animation

`crui::animate` moves one property of a widget from one value to another, and a task can wait for it to end.

Header: `<crui/crui.hpp>`, the core.

## A fall and a rise

The ball of `examples/bounce` falls and rises in tasks that each await one animation, eased by curves from the token file:

<!-- snippet: examples/bounce/scene.hpp fall -->
```cpp
// One fall from `height`, or one rise to it.
inline crui::task<> fall(crui::view<"obj"> box_view, int height) {
  co_await crui::animate(
    box_view, {.y = {(landing - height) * px, landing * px}}, fall_time(height), *tok.motion.fall
  );
  squash = 100 * height / drop_height;
}
inline crui::task<> rise(crui::view<"obj"> box_view, int height) {
  co_await crui::animate(
    box_view, {.y = {landing * px, (landing - height) * px}}, fall_time(height), *tok.motion.rise
  );
}
```

The [task](tasks.md) that calls them is the whole scene: a ball that bounces lower each time and squashes, with a shadow under it. `tests/example_bounce.cpp` steps its clock and pins the motion, and its pictures at fixed times.

## What can move

<!-- snippet: tests/docs_examples.cpp open -->
```cpp
crui::task<> open(crui::view<"arc"> arc) {
  co_await crui::animate(arc, {.value = {0, 100}}, 300 * ms);
  bool finished = co_await crui::animate(arc, {.width = {80 * px, 120 * px}}, 200 * ms);
  if (!finished) co_return;  // the arc was deleted
}
```

`crui::animatable<"arc">` lists the properties that take one number: a whole number, a length, an angle, an opacity. It is generated from the same setters as `crui::props<"arc">`.

Both ends have the property's type. `.width = {0, 100}` is a compile error, and so is `{10 * px, 50 * pct}`.

## Style values: opacity, translation, scale

The plain call moves the local style values of the main part too: every style property that takes one number, each with its own type. `crui::animatable<"label">` lists them after the widget's own.

<!-- snippet: tests/docs_examples.cpp appear -->
```cpp
crui::task<> appear(crui::view<"label"> label) {
  co_await crui::animate(label, {.opa = {0 * pct, 100 * pct}}, 220 * ms, crui::ease::out_quad);
  co_await crui::animate(label, {.translate_y = {0 * px, -24 * px}}, 220 * ms);
}
```

`crui::in<"part", "state">(view)` names the part and the state whose local style value the animation moves, as `crui::on` names them for a style. One name is a part or a state (`crui::in<"indicator">`, `crui::in<"pressed">`); two are the part and then the state. Behind `crui::in` the struct is `crui::animatable_style<>`: every style property that takes one number is a member, `width` and `height` included.

<!-- snippet: tests/docs_examples.cpp press -->
```cpp
crui::task<> press(crui::view<"arc"> arc) {
  co_await crui::animate(crui::in<"indicator">(arc), {.arc_width = {2 * px, 8 * px}}, 120 * ms);
  co_await crui::animate(crui::in<"knob", "pressed">(arc), {.opa = {20 * pct, 100 * pct}}, 120 * ms);
}
```

- A name that is both a widget setter and a style property (`width`, `height`, `x`, `y`) is the widget's in the plain call. The style value is reached through `crui::in`.
- The animation sets `from` at once, as it does for a widget setter; it does not read what a theme or a look gives. The value stays at `to`, or where it was when the animation was deleted, and a local value beats a theme, a look and `.style`: nothing but another local value changes it afterwards.
- Two selectors are two animations that run side by side. Two animations of one property in one selector replace each other, and `{.opa = ...}` and `crui::in<"main">(view)` are one selector.
- Colors, fonts, enums and pointers are not numbers: they are no members. A shorthand such as `pad_all` is one number for LVGL, and sets four properties: do not animate it and one of its parts together.
- Known limit: nothing removes a local value that an animation has set. It stays, and beats the theme, until another local value replaces it.
- `crui::in` costs a file nothing until it calls `crui::animate`; the properties are found by reflection from LVGL's `lv_obj_set_style_*` functions.

## A state that moves

`crui::animate(state, to, time)` moves a state from the value it has to another, and everything that follows the state follows the move: a place, a size, a style value, a text.

<!-- snippet: examples/follow/main.cpp glide -->
```cpp
// The dot goes to the end of its track and comes to rest there: the animation moves the
// state, and the dot, its opacity and the slider follow.
crui::task<> glide() { co_await crui::animate(along, crui::percent{100}, slide, crui::ease::out); }
```

The state holds one whole number: a length, a `crui::percent`, a `crui::counter`, a named number, an integer, or a quantity with an integer number. A bool, an enum, a colour and a text change at once, so animating one is a compile error (`animate_state_not_a_number`). A newer animation of a state takes over from the older one, from where the state stands, and the older wait gives false. The move starts where the state stands when the task waits for it, also when the animation was made earlier. The way between the two ends is at most 1,048,576 (2^20): LVGL works the values between them out in 32 bits, and a longer way is a contract violation. A curve that goes far past its end shortens that way by as much as it goes (to half for a curve that goes to four times its end), and a path that leaves its two ends needs room for those values within 32 bits. Both are checked when the task waits, with the value the state has then. No widget ends the task that waits, so spawn it with the owner it belongs to. The state outlives its animation, as a `constinit` global does.

## How the value moves

A fourth argument says how the value moves:

- a name from `crui::ease`: LVGL's own paths and named curves, such as `crui::ease::in_quad`, `out_back` and `bounce`;
- a `cubicBezier` design token, such as `*tok.motion.fall` above;
- a `crui::bezier`, as in CSS.

Without it the value moves at one speed.

## When it ends

The result is `true` when the animation ran to its end. It is `false` when something stopped it: a newer animation of the same property took over, or LVGL's `lv_anim_delete()` removed it.

Cancelling the task, or losing in `crui::first`, deletes the animation.
