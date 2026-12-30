# Screens with a way back

`crui::navigator` holds the screen a program shows and the screens it goes back to. The program asks to go somewhere, and never writes the screen itself, so every screen has a way back: also the one that a task or a message opened.

Header: `<crui/navigator.hpp>`; `<crui/shown.hpp>` for its pages, and `<crui/one_of.hpp>`, which that one includes, for the `crui::held` that `.on_shown` gets.

## The screens and the history

<!-- snippet: examples/navigation/main.cpp navigator -->
```cpp
enum class screen { menu, torch, message, home };
constinit crui::navigator nav{screen::home};  // the screen that is always underneath
```

| Call | What it does |
|---|---|
| `nav.go(s)` | Shows `s` over the screen that stands. When `s` is in the history already, goes back to it |
| `nav.back()` | Shows the screen before. Nothing on the home screen |
| `nav.home()` | Shows the home screen; every other one leaves the history |
| `nav.replace(s)` | Shows `s` in the place of the screen that stands. On the home screen it is `go(s)` |
| `nav.close(s)` | Takes `s` out of the history, wherever it stands. For the current screen that is `back()` |
| `nav.current()` | The screen that is shown |

A screen stands in the history once. So no circle of screens can form, and the history never holds more screens than the enum names: its room is part of the object, nothing is allocated, and nothing overflows. `constinit` makes it before the program starts.

The history of the program on this page, from the home screen up:

| Step | History |
|---|---|
| start | home |
| a swipe up on the home screen: `go(menu)` | home, menu |
| a tap on Torch: `replace(torch)` | home, torch |
| a message arrives: `go(message)` | home, torch, message |
| the phone takes it back: `close(message)` | home, torch |
| a swipe up: `back()` | home |

<!-- snippet: examples/navigation/main.cpp open -->
```cpp
// What the menu opens takes the menu's place: the way back from the torch is the home screen.
constexpr auto menu = crui::column(
  crui::button(
    {.size = {96 * px, 48 * px}, .on_clicked = [] { nav.replace(screen::torch); }},
    crui::label({.align = "center", .text = "Torch"})
  )
);

// A message comes over whatever screen is open, and the way back from it is that screen.
void receive() { nav.go(screen::message); }

// The phone takes it back: it leaves the history, also when another screen lies over it.
void withdraw() { nav.close(screen::message); }
```

The home screen is always at the bottom. `nav.close(screen::home)` is a contract violation, and so is a value that is no enumerator.

## Show it

<!-- snippet: examples/navigation/main.cpp shown -->
```cpp
constexpr auto ui = crui::group(
  crui::shown(
    nav,
    {.back = crui::swipe_from("bottom", 24 * px), .on_back_at_home = [] { nav.go(screen::menu); }},
    crui::is<screen::home>(home), crui::is<screen::menu>(menu), crui::is<screen::message>(message),
    crui::is<screen::torch>(torch, {.on_shown = &light, .on_left = &put_out})
  )
);
```

The arms, the pages of other files and the transitions are those of [pages that follow a state](mounting.md#pages-that-follow-a-state). Every enumerator needs an arm. The direction of a change is still the order of the enumerators, and not the history: a screen comes from the same side however it was opened.

## The gesture that goes back

`.back` names one gesture for every screen: a swipe that starts within a depth of an edge, `"left"`, `"top"`, `"right"` or `"bottom"`, and goes away from it. In a program with design tokens the depth is one: `crui::swipe_from("bottom", tok.layout.edge)`.

The strip along that edge belongs to the library and lies over every page, inside the padding of the widget that shows them. So no page can swallow the gesture, also not one that scrolls, and the gesture works while pages slide. The other side of it: a press that starts on the strip reaches no page. A tap there does nothing, and nothing scrolls. Keep what a finger taps out of it.

On the home screen nothing is before. The gesture calls `.on_back_at_home` there; without that handler the strip is gone while the home screen stands, and the home page gets the presses at its edge.

A screen that is left another way says so in its arm: `crui::is<screen::menu>(menu, {.no_back_swipe = true})`. While it is the current screen the gesture does nothing, also while its page still slides in. The strip takes the press there as on every other screen, so the edge behaves the same everywhere, and `nav.back()` still goes back. The watch's applications come up with the gesture from the home screen; over them the same swipe would send them away again, so they say it and are left downward.

Leave `.back` out, and the build stops:

<!-- message: navigator_no_back -->
```text
error: static assertion failed: crui::shown(nav, ...) needs the gesture that goes back, one for every screen: crui::shown(nav, {.back = crui::swipe_from("bottom", tok.layout.edge)}, ...).
```

A button may go back too: its handler calls `nav.back()`.

## Clean up when a screen leaves

`.on_left` of an arm runs when its screen leaves the history: not when another screen lies over it, and also when it is closed from under others.

<!-- snippet: examples/navigation/main.cpp torch -->
```cpp
constexpr auto torch = crui::column(crui::label({.text = "Torch"}));
void light(crui::held<torch>) { lit = true; }
void put_out() { lit = false; }  // when the torch leaves the history, however it leaves
```

- It runs before the next frame, before the page of the new screen is built. `crui::settle()` runs it at once.
- An arm of several screens is left with the last of them.
- A screen that leaves and comes back before the next frame has not left. One that comes and goes before it has.
- A page of another file names it in its own file: `crui::page_of<ui, {.on_left = &put_out}>`.
- It runs while the tree that shows the navigator is mounted, and must not end that tree.

## Follow the screen

A `crui::computed` and a `crui::effect` take a navigator as they take a state, and only read it:

<!-- snippet: examples/navigation/main.cpp follow -->
```cpp
// What follows the navigator reads the screen as it reads a state.
constinit crui::computed at_home{[](screen s) { return s == screen::home; }, nav};
```

A property follows such a value with `crui::bind(at_home)`. They hear of a change of the screen, and not of one below it.

A handler, an effect or an `.on_left` may navigate while a change is being told. Everybody told after it reads the newest screen, and is told of it once.

## What the compiler checks

- the program sets the screen, `nav = screen::menu` (`navigator_assigned`) or `nav.set(screen::menu)` (`navigator_set`): the message names `go` and `replace`;
- a screen has no arm (`navigator_missing_screen`);
- no gesture goes back (`navigator_no_back`, `navigator_no_options`), or its edge is none of the four (`navigator_unknown_edge`) or has no depth (`navigator_no_depth`);
- the home screen of a constant navigator is no enumerator (`navigator_home_no_screen`);
- a property is bound to the navigator itself (`navigator_bound`);
- `.on_left` or `.no_back_swipe` in a `crui::shown` of a state, which has no history and no way back (`shown_on_left_state`, `shown_no_back_swipe_state`).

It does not check that something on the screen opens each screen: a handler's body is not visible to it. A [scenario](scenarios.md) that visits every screen shows that.

## A state or a navigator

Tabs beside each other, the steps of a form and a mode of the device are a `crui::state`: there is nothing to go back to. Screens that lie over each other are a navigator. [The watch](watch.md) uses both: the navigator for its screens, and a state for the three home screens beside each other.
