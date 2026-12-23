# A navigator with history

Built 2026-12-23 as `include/crui/navigator.hpp`; the page for users is [Screens with a way back](../navigation.md). The owner chose the shape: the library owns the current screen and the history, code cannot set the screen directly, and one gesture for the whole program goes back.

## Why

The watch kept its way back in two variables of one screen each (`under` in `state.hpp`, `before_message` in `messages.cpp`), and three places wrote the current screen. Two scenarios in `examples/watch/scenarios/messages.cpp` showed what that cost. Both failed before the watch used the navigator and pass with it. `measured` 2026-12-23

| Scenario | What the wearer sees |
|---|---|
| `message_way_back` | A message over the applications, a look at the quick settings, back, CLOSE, a swipe down: the closed message is on the screen again. `under` still names it. |
| `message_over_torch` | A message over the lit torch, then a swipe to the face: the torch stays lit there. The message sets the state itself, past `show()`, which puts the torch out. |

## What others do

| Finding | Source | Mark |
|---|---|---|
| Navigation 3 for Compose: the program owns a list of keys, adds one to go on and removes one to go back; the display shows what the list says. | [Android, basics](https://developer.android.com/guide/navigation/navigation-3/basics) | `summary` 2026-12-23 |
| SwiftUI: a `NavigationStack` shows a root and what a path holds over it; the program changes the path. | [Apple, Navigation](https://developer.apple.com/documentation/swiftui/navigation.md) | `summary` 2026-12-23 |
| Wear OS: a swipe to the right goes one back, and Google advises against turning it off. | [Android, navigation on a watch](https://developer.android.com/training/wearables/design/navigation) | `summary` 2026-12-23 |

In both frameworks the program can put anything on the list, so nothing proves that a screen can be left.

## The shape

```cpp
inline constinit crui::navigator nav{screen::home};  // the screen that is always underneath

nav.go(screen::timer);            // over the screen that stands
nav.back();                       // the screen before; nothing on the home screen
nav.home();                       // back to the first
nav.replace(screen::map);         // in the place of the screen that stands, which leaves
nav.close(screen::notification);  // out of the history, wherever it is: the phone took the message back
nav.current();                    // what is shown; there is no set()

crui::shown(nav, {.back = crui::swipe_from("bottom", tok.layout.edge), .on_back_at_home = &open_the_launcher},
            crui::is<screen::home>(home_page), ...)
```

- **A screen stands in the history once.** Going to one that is there already goes back to it. So the history never holds more than the enum has names: its size is known at compile time, it allocates nothing and cannot overflow, and no circle of screens can form.
- **The way back exists by construction** for every screen, also when a task or the phone opened it.
- **A screen that is left can clean up.** `.on_left` of an arm runs when its screen leaves the history, not when another lies over it. The torch goes out there.

## Decided while building

| Question | Answer | Why |
|---|---|---|
| How a program says its way back | One gesture, `.back`, required. A button may call `nav.back()` besides | Owner, 2026-12-23 |
| Who takes the gesture | A strip of the library over all pages | A page that scrolls or keeps its swipes would take it otherwise: LVGL sends no swipe once a scroll started, and sends one to the pressed widget first |
| A tap or a scroll that starts on the strip | It goes nowhere | LVGL gives a press to one widget. The depth of the strip is the price, so a screen keeps its targets out of it |
| The gesture on the home screen | `.on_back_at_home`; without it the strip is hidden and the page gets its edge | The watch opens its launcher there |
| An application opened from the launcher | `nav.replace(s)` | The way back is the face, as before |
| The direction of a transition | The order of the enumerators, as for a state | The quick settings come from above and the launcher from below. With the order of the history both would come from the same side, because both are opened with `go` |
| When `.on_left` runs | Before the next frame, before the new page is built | The one place where the pages change too; a handler that goes and comes back in one step tears nothing down |
| A screen that came and went between two frames | `.on_left` runs | A task may have started something for it |
| `crui::bind(nav)` | Refused, with a message that shows a `crui::computed` | The one property that takes an enum is `.selected`, and it writes back |
| `nav.close(home)` | A contract violation at run time, not a compile error | Which screen is home is a value inside the object, not part of its type |
| The screens beside the face (`side`) | A state of their own, one page of the navigator | Nothing lies over anything, so there is nothing to go back to |
| The torch under a message | It stays lit, and CLOSE or the swipe goes back to it | The owner, 2026-12-23: a message must not leave the wearer in the dark |

## What the compiler checks

- Every enumerator has an arm, so also the home screen.
- A program that shows a navigator says how the user goes back, or it does not compile.

## What it does not prove

That something on the screen opens each screen: a handler's body is not visible to the compiler. A scenario that visits every screen shows it.
