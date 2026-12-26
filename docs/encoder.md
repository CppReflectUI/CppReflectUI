# A rotary encoder

A knob, a jog wheel or the bezel of a watch is a `crui::encoder`: an object of the program, tied to a display, that the platform feeds turn by turn. A turn moves the focus. A widget that takes turns gets them instead, as a value.

Header: `<crui/encoder.hpp>`.

It is in `#include <crui/encoder.hpp>` (see [Which header](which-header.md)), and it is not part of `<crui/crui.hpp>`.

## The smallest example

Declare the encoder after its display and before the widgets:

<!-- snippet: tests/encoder.cpp declare -->
```cpp
  crui::encoder knob{display};  // before the widgets: they join its focus order as they are made
  auto root = crui::mount<ui>(display.screen());
```

The platform pushes what happened, and LVGL reads it at the next step:

- `knob.turn(crui::counter{2})`: two steps clockwise. A negative count is the other way.
- `knob.press()` and `knob.release()`: the button of the knob.

## What a turn does

**It moves the focus.** A turn moves the focus to the next or the previous widget, and a press clicks the focused widget. A press on a widget with a value (a slider, an arc, a roller) starts its edit: turns then change the value, and a press ends the edit. A press never goes to a widget that is hidden: the focus moves on to the next one that can be seen, and without one the press is lost. A turn finds a focus where there is none: LVGL leaves the focus order without one when its first widget is made inside a hidden widget, and drops every turn from then on, so here the first step of a turn gives the focus to the first widget that can be seen, or to the last one for a turn the other way. The rest is LVGL's encoder, unchanged, and a device with a knob and no touch screen reaches every button with it.

**A widget takes the turns.** A widget with `.on_turned` gets the turns as a `crui::counter`, signed by the direction, and the focus stays where it is:

<!-- snippet: tests/encoder.cpp handler -->
```cpp
// The steps a ring got: clockwise is positive.
crui::state<crui::counter> volume{crui::counter{40}};
void ring_turned(crui::counter steps) {
  volume.update([&](crui::counter v) { return crui::counter{v.value + 5 * steps.value}; });
}
```

A task waits for the next turn of a widget with `co_await crui::turned(widget)`. The widget takes turns while the task waits:

<!-- snippet: tests/encoder.cpp wait -->
```cpp
// A task that waits for the next turn of a widget.
int waited = 0;
crui::counter waited_for{};
crui::task<> wait_for_a_turn(crui::obj dial) {
  waited_for = co_await crui::turned(dial);
  ++waited;
}
```

As an arm of `crui::first` it is `crui::turned(dial).then([](crui::counter steps) { ... })`.

## Which widget gets a turn

Of several widgets that take turns, the one drawn last gets it: a widget of the top layers before one of the screen, and a later child before an earlier one. A hidden widget takes none, and neither does a widget inside a hidden one. A page of `crui::shown` that leaves takes none either, from the moment the next page starts to come in. So a page that listens gets the turns while it is shown, and the focus gets them on a page that does not listen.

## The focus order

The first encoder of a program makes the focus order, and every focusable widget made after it joins it: buttons, sliders, arcs and the other widgets that LVGL lets a key reach. A widget made before the encoder is not in the order, which is why the encoder is declared before the tree is mounted.

## What a platform feeds

A platform object, such as a window with a mouse wheel, is given to the encoder: `crui::encoder wheel{display, window}`. The encoder calls `window.attach(feed)` with a `crui::encoder_feed`, and `window.detach(feed)` when it ends; the window calls `turn`, `press` and `release` on the feed. `knob.handle()` gives the same feed to code that keeps it another way. Feed the encoder from the code that steps the application, not from an interrupt.

## Limits and costs

- The queue holds 8 samples; `crui::encoder<4>` names another size, up to `crui::most_encoder_samples`, 64.
- A full queue adds a turn to its newest sample. It refuses a press or a release it cannot keep: `press()` and `release()` then return false.
- LVGL keeps the device and its read timer on its heap, 488 bytes on a 64-bit host (test `encoder`, 2026-12-10). CppReflectUI allocates nothing.
- Finding the widget that takes a turn walks the widgets of the display once for each turn.
- A keypad and hardware buttons are not built yet: see the [roadmap](https://cppreflectui.github.io/status.html#roadmap).

## The compiler's messages

| Mistake | Message | Test |
|---|---|---|
| `crui::encoder` without its header | `crui::encoder is in <crui/encoder.hpp>: add #include <crui/encoder.hpp>` | `missing_header_encoder` |
| `crui::turned` without its header | `crui::turned is in <crui/encoder.hpp>: add #include <crui/encoder.hpp>` | `missing_header_turned` |
| An encoder of a temporary display | `the encoder keeps a pointer to its display: declare the display first, then the encoder` | `encoder_temporary_display` |
