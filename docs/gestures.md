# Swipes, holds and drags

A finger that moves across a page is a swipe; a finger that stays on a widget is a hold. A swipe gives its direction as a value, to a handler or to a task that waits for it. A hold gives its progress in a state. A drag makes states follow the finger, and with two fingers a size and a heading too.

Header: `<crui/gesture.hpp>`; `<crui/pointer.hpp>` for the limits; `<crui/touch.hpp>` for two fingers.

Both are in `#include <crui/gesture.hpp>`, and the pointer is in `#include <crui/pointer.hpp>` (see [Which header](which-header.md) and [Input](input.md)). Neither is part of `<crui/crui.hpp>`.

## The smallest example

A page that takes a swipe with a handler, and a task that waits for one:

<!-- snippet: tests/gesture.cpp page -->
```cpp
constexpr auto ui = crui::column(
    {.id = "page", .scroll_dir = "none", .size = {320 * px, 240 * px}, .on_swiped = &on_swipe},
    crui::button({.id = "ring", .ext_click_area = 4, .size = {100 * px, 40 * px}}),
    crui::box({.id = "scroller", .scroll_dir = "ver", .size = {300 * px, 100 * px}},
            crui::box({.id = "tall", .size = {300 * px, 400 * px}})),
    crui::box({.id = "quiet", .align = "bottom_right", .gesture_bubble = false, .size = {80 * px, 20 * px}}));
```

<!-- snippet: tests/gesture.cpp waits -->
```cpp
int waited = 0;
crui::swipe waited_for = crui::swipe::left;
crui::task<> wait_for_a_swipe(crui::obj page) {
  waited_for = co_await crui::swiped(page);
  ++waited;
}
crui::task<> wait_for_left_or_right(crui::obj page) {
  waited_for = co_await crui::swiped<crui::swipe::left, crui::swipe::right>(page);
  ++waited;
}
```

`.on_swiped = &on_swipe` is called with the direction, `crui::swipe::left`, `right`, `up` or `down`: the way the finger moved. A handler that takes nothing, or the event, hears the swipe too. `co_await crui::swiped(page)` gives the same value. The filter `crui::swiped<crui::swipe::left, crui::swipe::right>(page)` ignores the other directions and goes on waiting. As an arm of `crui::first` it is `crui::swiped(page).then([](crui::swipe d) { ... })`.

## How it works

- LVGL sends a swipe while the finger is still down, when it has moved the distance of the gesture limits, in the direction of the larger movement. A swipe that starts anywhere on the page counts, also on a button.
- It goes to the widget that was pressed if that keeps gestures, and otherwise to its first ancestor that does. Every widget passes gestures on, and a swipe that reaches no widget that keeps them is lost. A wait for a swipe, and `.on_swiped`, make their widget one that keeps them, so the nearest page that waits gets the swipe and a wait above it sees nothing. A wait gives the swipes back when it ends, by a swipe or by its task's end, so the next swipe reaches the page above again; `.on_swiped` keeps them for the widget's life.
- A drag that LVGL takes as a scroll is no swipe.
- A swipe that a wait or `.on_swiped` takes ends the press: the button it started on is not clicked when the finger is lifted. A wait for other directions leaves the press alone.

## Hold

<!-- snippet: tests/gesture.cpp hold -->
```cpp
crui::state<crui::percent> progress{crui::percent{0}};
int hold_result = -1;  // -1: not done, 0: false, 1: true
crui::task<> hold_the_ring(crui::obj ring, crui::duration time) {
  hold_result = co_await crui::hold(ring, time, progress) ? 1 : 0;
}
```

`co_await crui::hold(ring, 1 * sec, progress)` gives `true` when the finger stayed on the widget for the whole time, and `false` when it was lifted before, or the drag became a scroll. While it stays, `progress` goes from 0 to 100; a hold that ends before its time, whether the finger left or the wait was ended by a deleted widget or by another wait of `crui::first`, puts it back to 0. A bar or an arc follows the state through `crui::computed`. If the finger is down when the wait begins, the time runs from then. The state must outlive the wait.

## Drag

<!-- snippet: tests/dragged.cpp wait -->
```cpp
constexpr int pan_start = 100;
constexpr int pan_last = 400;
constexpr int level_last = 50;

// How far the view has gone over the grid, sideways, and a level that the finger raises and lowers.
constinit crui::state<crui::length> pan{pan_start * px};
constinit crui::state<crui::counter> level{crui::counter{0}};

int drags = 0;
crui::drag_speed left_at{};
crui::task<> follow_the_finger(crui::obj grid) {
  left_at = co_await crui::dragged(grid, {.x = crui::against_finger(pan, 0 * px, pan_last * px),
                                          .y = crui::with_finger(level, crui::counter{0}, crui::counter{level_last})});
  ++drags;
}
```

`co_await crui::dragged(grid, {.x = ..., .y = ...})` makes states follow the finger while it is down on the widget or on anything inside it, and ends when the finger is lifted. Each direction names one state and its two limits; a direction that is left out moves nothing.

- `crui::with_finger(state, low, high)` moves the state as the finger moves: the place of a thing under the finger. `crui::against_finger(state, low, high)` moves it the other way: how far a view has gone over its content. The state stops at a limit while the finger goes on, and comes back as soon as the finger does.
- The state is one whole number, as for `crui::animate`: a length, a `crui::counter`, a `crui::percent`, a named number. One pixel of the finger is one step of the state.
- A press that stays within `.starts_after` (10 px, LVGL's limit for a scroll) in the directions that have a state is a tap: its widget is clicked as ever, and the wait goes on to the next press. Past it the drag begins with LVGL's next read, the states take the whole way of the finger, the pressed widget is no longer pressed, and it gets no click when the finger leaves.
- The wait gives a `crui::drag_speed`: how fast each state moved when the finger left, as its number for one second (`left_at.x.value`), from the last reads of the pointer. A finger that rested before it left gives 0. With it the program lets the state run on or settles it with `crui::animate`, which takes over from where the state stands. A drag that begins takes its states back from such an animation: the animation's wait ends with `false`, and the finger goes on from where the state stands.
- A press that LVGL takes as a scroll is no drag: the widget and what is in it do not scroll in a direction that is dragged (`.scroll_dir = "none"`, or `"ver"` for a drag sideways).
- Every wait whose widget holds the pressed one follows the press: a list dragged up and down inside a page dragged sideways both go on, each with its own state. Two waits with a state in the same direction both move theirs.
- A drag ends as a lifted finger does when the widget under the finger is deleted, or when LVGL takes the press away. A second pointer on the same widget neither moves the states nor ends the drag.
- A press that is dragged is no swipe, as one that scrolls is none: a page with `.on_swiped` around a dragged list gets the swipes in the directions that nothing follows, and none once the drag has begun.
- The release of a press that was dragged clicks nothing: no click, no single, double or triple click, also when the wait has ended before the finger left.
- A length in percent is moved in percent, one for a pixel, and may go through zero: limits of `-10 * pct` and `10 * pct` are a range.
- A wait sees the pointers that exist when it starts, so the pointer is declared before the task is spawned. The states must outlive the wait.

## Two fingers

<!-- snippet: tests/dragged_two.cpp wait -->
```cpp
constexpr crui::scale smallest{64};
constexpr crui::scale largest{1024};
constexpr int far = 2000;

// How large the sheet is drawn, which way it is turned, and where its middle lies from the middle of its widget.
constinit crui::state<crui::scale> zoom{crui::scale{}};
constinit crui::state<crui::decidegrees> heading{crui::decidegrees{0}};
constinit crui::state<crui::length> across{0 * px};
constinit crui::state<crui::length> down_the_sheet{0 * px};

int drags = 0;
crui::drag_speed left_at{};
crui::task<> follow_two_fingers(crui::obj sheet) {
  left_at = co_await crui::dragged(sheet, {.scale = crui::with_pinch(zoom, smallest, largest),
                                           .turn = crui::with_twist(heading),
                                           .x = crui::with_finger(across, -far * px, far * px),
                                           .y = crui::with_finger(down_the_sheet, -far * px, far * px)});
  ++drags;
}
```

Two fingers on a `crui::touch` ([A touch panel with two fingers](input.md#a-touch-panel-with-two-fingers)) size and turn what is dragged: a drag takes `.scale` and `.turn` beside its two directions.

- `crui::with_pinch(zoom, low, high)` names a state of `crui::scale` and its two limits. The scale grows as the fingers go apart, by how far apart they went: fingers twice as far apart double it. `crui::scale{256}` is the thing's own size, as LVGL counts it, so `crui::scale{128}` is a half.
- `crui::with_twist(heading)` names a state of `crui::angle` or of `crui::decidegrees`. The heading turns as the line between the fingers turns, clockwise for a growing number; it goes from 0 up to a full turn and begins again. A state of whole degrees turns in whole degrees, so what must turn smoothly, such as a map, takes `crui::decidegrees`.
- With a scale or a turn, `.x` and `.y` are lengths in pixels: where the point lies that the thing is sized and turned about, counted from the middle of the dragged widget. They move so that what is under each finger stays under it, also at a limit of the scale as far as that allows. The program draws the thing at that place, size and heading; the drag only moves the states.
- Such a drag begins when one of two fingers has gone `.starts_after`. A second finger joins a drag that runs, and a finger that leaves lets the other go on.
- A lift while two fingers are down, or just after one of them left, gives no speed: the last finger of a pinch slides as it goes, and nothing should run on from that.
- A pointer of one finger (`crui::pointer`) leaves the scale and the heading as they are; the directions follow its finger.

## The limits

The thresholds belong to the pointer. The defaults are LVGL's:

| Limit | Default | What it decides |
|---|---|---|
| `swipe_distance` | 50 px | how far the finger goes before a swipe is sent |
| `swipe_speed` | 3 px | how far it goes in each read of LVGL, 33 ms; a slower drag starts the count again |
| `scroll_limit` | 10 px | how far it goes before a drag is a scroll |
| `long_press` | 400 ms | the time of LVGL's own long press, one for the device; a hold has its own time |

A design keeps them as a token group `gesture`, and the pointer takes it: `crui::pointer mouse{display, tok.gesture}`. Without a group, `crui::gesture_limits{.swipe_distance = 30 * px}` is one with the other members at their defaults. Signal's design has the group with these values.

## What you can do

- Turn the swipes off for part of a page: `.gesture_bubble = false` on a widget that no wait names. It keeps the swipes of what lies in it, and nothing above it sees them. A brewing page does this, and still takes a hold.
- Let a list scroll up and down and keep the swipes sideways: `.scroll_dir = "ver"` on the list. A list with the default direction takes a sideways drag as an elastic scroll, and gives no swipe. A page that is no scroll container needs `.scroll_dir = "none"` for the same reason.

## What the compiler checks

The progress of a hold is a state of percents:

<!-- message: hold_progress_not_percent -->
```text
error: use of deleted function 'void crui::hold(const V&, crui::duration, crui::state<T>&) [with V = crui::view<crui::detail::fixed<4>{"obj"}>; T = int]': crui: the progress of crui::hold is a crui::state<crui::percent>: crui::state<crui::percent> progress{crui::percent{0}}. It goes from 0 to 100 while the finger stays.
```

A drag names what it moves:

<!-- message: dragged_names_nothing -->
```text
error: use of deleted function 'void crui::dragged(const V&) [with V = view<detail::fixed<4>{"obj"}>]': crui: crui::dragged names the states that follow the finger: crui::dragged(widget, {.x = crui::against_finger(pan, first, last)}), with .y for the other direction.
```

and the state of a direction is one whole number:

<!-- message: dragged_state_not_a_number -->
```text
error: use of deleted function 'crui::detail::drag_axis crui::with_finger(state<T, O>&, std::type_identity_t<_T1>, std::type_identity_t<_T1>) [with T = bool; O = override; std::type_identity_t<_T1> = bool]': crui: a finger moves a state of one whole number: a length, a crui::percent, a crui::counter, a named number, an integer or a quantity with an integer number.
```

Two fingers size a state of `crui::scale`:

<!-- message: dragged_pinch_not_a_scale -->
```text
error: use of deleted function 'crui::detail::pinch_axis crui::with_pinch(state<T, O>&, std::type_identity_t<_T1>, std::type_identity_t<_T1>) [with T = length; O = override; std::type_identity_t<_T1> = length]': crui: two fingers size a state of crui::scale: crui::state<crui::scale> zoom{crui::scale{256}}, and crui::with_pinch(zoom, crui::scale{128}, crui::scale{1024}). 256 is the thing's own size.
```

they turn a state of an angle:

<!-- message: dragged_twist_not_an_angle -->
```text
error: use of deleted function 'crui::detail::twist_axis crui::with_twist(state<T, O>&) [with T = counter; O = override]': crui: two fingers turn a state of crui::angle or of crui::decidegrees: crui::state<crui::angle> heading{0 * crui::deg}, and crui::with_twist(heading).
```

and neither is a direction:

<!-- message: dragged_pinch_as_a_direction -->
```text
error: use of deleted function 'crui::detail::pinch_axis::operator crui::detail::drag_axis() const': crui: a scale follows two fingers: it is the .scale of crui::dragged, not its .x or .y.
```

## What it costs

- No scan of LVGL's names: a wait is an event handler on the widget, and a hold is one animation while the finger stays. A hold allocates one animation of LVGL while it runs, and one with a progress a small record for as long as it waits (without memory for it the task ends, as for any wait); a swipe allocates nothing.
- `.on_swiped` is one more handler member of every widget in a props struct; it adds one name to the 80 or so handlers.

## Limits

- The swipe is sent while the finger is down, once for each press. A page of `crui::shown` does not follow the finger yet: a program drags its own states with `crui::dragged`.
- A drag follows one finger of a `crui::pointer` and two of a `crui::touch`; a third finger is not followed. It begins one read of the pointer after the finger passed the limit, because LVGL decides on a scroll after it has told the widget of a read.
- A drag with two fingers begins on the first read where one of them has gone `.starts_after`, so the way one finger went before the second landed, at most that far, is not in the first step. LVGL's own long press still fires while two fingers press; `crui::hold` ends at the second finger, as it is built on the pressed state.
- A drag with a scale and a turn moves its states one after another: a watcher of the scale sees the new scale with the old place. Draw from the states in a handler of the display, not from a watcher of one of them.
- A drag allocates one event handler of LVGL for each pointer while it waits, and one on the pressed widget while a press is followed; what holds back the click of a release is one more until that click or the next press.
- A wait or a handler on a page makes the page keep the swipes: a handler on the screen and one on a page inside it do not both fire; the page's does.
