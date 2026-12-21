# A pointer

A mouse or a touch panel is a `crui::pointer`, an object of the program tied to a display, as the display is tied to the application. It is in its own header: `#include <crui/pointer.hpp>`.

Header: `<crui/pointer.hpp>`; `<crui/touch.hpp>` for a panel with two fingers.

## Fed by the platform

The platform tells the pointer what happened, in order: `press(at)`, `move(to)` and `release()`, or `feed(at, crui::pressed)` and `feed(at, crui::released)`. A position is a `crui::point` in pixels of the display. A platform object can feed it instead: `crui::pointer mouse{display, window}` gives the window a handle, `crui::pointer_feed`, that it calls with each event of its mouse.

<!-- snippet: examples/window/main.cpp main -->
```cpp
int main() {
  crui::application app{crui::host};
  platform::sdl_window window{app, "CppReflectUI", frame};
  if (!window) return 1;
  crui::display display{app, frame, window};  // LVGL draws into the frame; the window shows it
  crui::pointer mouse{display, window};       // the window's mouse feeds it

  auto root = crui::mount<app::ui>(display.screen());
  if (!root) return 2;
  app::start(root);  // the application's task, on the mounted tree
  return app.run();  // until the window is closed
}
```

The samples wait in a queue inside the object, 16 by default, so CppReflectUI allocates nothing for them. LVGL reads its input every 33 ms and sees the state at that moment; without the queue a press and a release between two reads would be lost. LVGL takes the whole queue in one read, and a sample makes it read at the next step, without waiting for the period.

`crui::pointer<4> mouse{display}` makes the queue smaller; it holds at most `crui::most_pointer_samples`, 256, and a larger one is a compile error. When it is full, a move is merged into the newest sample, every press and release is kept, and a sample that does not fit makes `feed` return false. Feed the pointer from the code that steps the application, not from an interrupt.

## The application's loop

`app.run()` is the program's loop, as `exec()` is in other toolkits: it ends when the window is closed. A platform object joins the loop with a member `crui::in_loop`, which joins in the constructor and leaves in the destructor, and allocates nothing. Each step first polls every source that joined, in the order they joined: the window reads its events and feeds its pointer. Between two steps the first source that can wait (`wait(crui::duration)`) waits until the next step is due or an event comes; without one, the application's `idle` function does. A source is any class with `poll()`, the concept `crui::loop_source`, so a touch controller, a keypad or a socket joins in the same way.

Use `run()` when CppReflectUI owns the loop, and `step()` when something else does, such as a browser page that calls in once a frame, a test that steps time by hand, or a task of an RTOS. `step()` polls the sources too, so the application's code is the same either way. The browser example steps.

## Closing, hiding and showing the window

A close request of the window ends `run()`. The program can take it instead: `window.on_close(&decide)`, where `decide()` returns `platform::close::quit`, `platform::close::ignore` or `platform::close::hide`.

`window.hide()` and `window.show()` keep the display, its mounted trees and their state, and `run()` goes on while the window is hidden. A hidden window gets no input, and its display draws nothing: `display.visible()` is false. When it is shown, the display draws its whole screen once. A task tied to a tree goes on while the window is hidden, because the tree still exists; it ends when the tree is unmounted.

The display carries the visible state, whatever hides it. The platform writes it, `display.set_visible(false)`, when its window is hidden or minimised, and `true` when it is shown or restored. `display.hide()` and `display.show()` ask the panel to hide or show itself when it can, as the window can; a panel that cannot, such as a function, only changes the display's state, so a display without a window stops drawing too. `crui::display_of(widget)` is the display a widget is on.

## Asked by LVGL

A touch panel that is polled gives the pointer a function, which LVGL calls at each read:

```cpp
crui::pointer_sample read_panel() { return panel_touched() ? crui::pointer_sample{panel_at(), crui::pressed} : crui::pointer_sample{}; }
crui::pointer panel{display, &read_panel};
```

A lambda without captures works as well. A lambda that captures is a compile error, as is feeding a polled pointer: it has no queue.

## One application, three platforms

The applications of `examples/wasm` (`counter/app.hpp`, `bounce/app.hpp`) know no platform: a tree, states, handlers and a task, and what a platform needs: `app::width`, `app::height`, the tree `app::ui` and `app::start(root)`, which starts its task on the mounted tree. The platform mounts the tree and checks the result. Each platform gives them a `crui::display` and a `crui::pointer`:

- The browser page: `examples/wasm/platform.cpp` feeds the pointer with each event of the page as it comes, a press, a move or a release; a press and a release within one frame both wait in the queue for the next step.
- The desktop window: `examples/window/main.cpp`, shown above, through `examples/platform/sdl_window.hpp`, a window that shows the frame and a mouse that feeds the pointer. It is the one file that names SDL.
- A test: `tests/window_app.cpp` gives the counter a frame and a pointer fed from a script, and checks the clicks and the slider.

LVGL's own SDL driver is not used, and no platform calls LVGL's input functions.

## A touch panel with two fingers

A panel that reports two fingers is a `crui::touch`, in its own header: `#include <crui/touch.hpp>`. `crui::touch panel{display};` is fed in one of two ways:

<!-- snippet: tests/touch.cpp fed -->
```cpp
// A host that knows which finger is which numbers them, and says what each one did.
void spread(crui::touch<>& panel) {
  panel.press(0, {140, 120});
  panel.press(1, {180, 120});
  panel.move(0, {100, 120});
  panel.move(1, {220, 120});
}

// A chip that numbers nothing hands its whole report, in any order: each point is the finger it is nearest to.
void report(crui::touch<>& panel, std::span<const crui::point> points) { panel.seen(points); }
```

- For LVGL it is one pointer, as a `crui::pointer` is: taps, scrolls, swipes and drags of one finger go on as they do there. LVGL's pointer is where the first finger came down, and it moves by the mean way of the fingers that stay down, so it never jumps when a finger lands or lifts.
- A second finger takes the pressed state off the pressed widget, which ends a `crui::hold`, and the release then clicks nothing.
- What two fingers do is said by a drag, which takes a scale and a turn: see [Two fingers](gestures.md#two-fingers).
- It follows two fingers, `crui::touch<>::fingers`, numbered from 0. A third finger, or a third point of a report, is refused: the call returns `false`.
- A full queue folds a move into its newest sample while the same fingers touch. It keeps every landing and lift, and refuses a sample it cannot keep: the call returns `false`, and a host that numbers its fingers sends that lift or landing again at its next step, or it leaves the finger down. A chip's whole report (`seen`) mends itself, because the next report says where the fingers are.
- A platform object feeds it as one feeds a pointer: `crui::touch panel{display, board}` gives the board a handle, `crui::touch_feed`, that it calls with a finger, `feed(finger, at, crui::pressed)`, or with a whole report, `feed.seen(points)`.
- It takes the thresholds of the gestures as a pointer does: `crui::touch panel{display, tok.gesture}`.
- The desk window (`examples/platform/sdl_window.hpp`) feeds one: holding Option while dragging adds a second finger across the middle of the window, and two fingers on the trackpad are two fingers of the panel. The watch's board feeds one from the touch chip's own report, which the board reads itself, because the vendor's driver keeps one point.

## Other devices

A knob, a jog wheel or a bezel is a `crui::encoder`: see [A rotary encoder](encoder.md). A keypad is not built yet.

## The rules

- Declare the pointer after its display, and the display after its window: each ends before what it uses. A source of the loop is declared after the application; a temporary application is a compile error, and a source that outlives its application leaves the loop when the application ends.
- A pointer costs LVGL about 500 bytes of its heap on a 64-bit host: the device and its read timer.
- A test feeds the pointer and steps the application: a click is two samples and one step, with no wait.
