# Application and loop

A program starts LVGL with two objects, `crui::application` and `crui::display`, and calls no C function of LVGL.

Header: `<crui/crui.hpp>`, the core; `<crui/host.hpp>` for the system's clock; `<crui/pointer.hpp>` for a mouse.

## The smallest example

This is the `main` of the [quick start](quick-start.md). It draws one picture into memory and writes it to a file:

<!-- snippet: examples/quick_start/main.cpp main -->
```cpp
constinit crui::frame<320, 240> frame;  // the display's memory

int main() {
  crui::application app;              // LVGL starts; it stops when app goes out of scope
  crui::display display{app, frame};  // no panel; its look is the declared one

  auto root = crui::mount<ui>(display.screen());  // creates the widgets, and owns them
  if (!root) return 1;

  speed = 120 * km / h;  // the dial and the text follow
  return crui::write_png(display.screen(), "quick_start.png") ? 0 : 2;
}
```

`crui::application` starts LVGL, and stops it when it goes out of scope. `crui::display` draws into the frame; its last argument is the [theme](themes.md).

## How it works

The application owns LVGL's start and end, its clock and its loop. A display is tied to an application, and a pointer to a display, as each later object is declared after the one it uses.

The frame is the display's memory, a global of the program. Its type gives the size and the alignment that LVGL asks for, so LVGL never refuses it. LVGL ignores a buffer that is not aligned, and the screen stays empty.

`app.run()` is the program's loop. A platform object, such as a window, joins it with a member `crui::in_loop` and is polled before each step. A closed window ends `run()`, unless the program takes the request.

## What you can do

### Run in a window

A program for a desktop gives the display a window, and ends `main` with `return app.run();`:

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

`crui::application app{crui::host}` takes the operating system's clock. The window is the one file that knows SDL: [A pointer](input.md) says how a platform feeds the display and the pointer.

### Tell the time on a device

A device passes its own clock, `crui::application app{{.clock = &since_start}}`. Or it tells the time from a timer interrupt, `app.advance(5 * ms)`. A host that owns the loop, such as a browser page, calls `app.step()` once a frame.

### Send the picture to a panel

`crui::display display{app, frame, &changed}` calls `void changed(crui::area)` with the part of the frame that is new. A `crui::band<320, 240, 24>` holds 24 lines instead of the whole screen, and its panel function gets each piece: `void send(crui::area, std::span<const std::byte>)`.

### Slide pages as pictures

A page that slides is drawn again for every frame, all of it, and a small chip does not draw a full screen 60 times a second. Give the display room for two pictures, `crui::pictures_for<screen> room;` and `display.slide_with(room);`, where `screen` is the type of the display's frame or band, and a panel that can show pictures: an object with `void operator()(std::span<const crui::placed_picture>)` beside its other call. The pages of a `crui::shown` that fills the screen then slide as pictures of themselves. When a slide starts the display takes a picture of the page that leaves and of the one that enters, and for each frame it hands the panel the pictures and where each stands; LVGL draws nothing until the slide ends, and then the pages are back. No tree changes for it.

What is on a page stands still while it slides. The pictures are in the display's color format, so the panel copies lines; where no picture covers the screen it is black. A transition that changes something else than `.x`, `.y`, `.translate_x` or `.translate_y`, a screen that shows more than the pages, and a display of a band whose panel lacks the call all slide the pages themselves, as before. A page whose root has no background of its own has a black one in its picture.

A display of a `crui::frame` needs no such panel: it lays the pictures into its frame and tells its panel that the whole frame changed, so the desk window and the tests of a program slide its pages the way its board does.

While pages slide as pictures their widgets are hidden, so a picture of the screen's widgets taken then (`crui::write_png(screen, ...)`) shows no page. A test that wants the slide reads the frame, which holds what the panel shows.

`display.pictures_shown()` is the number of screens of pictures the display has shown. A test reads it before and after a page change: a change that added none was drawn by LVGL, page by page, which is the slow way on a small chip. `display.slides_pictures()` says whether the display has room and a way to show pictures at all.

The room has no initializer, so a board can place it in memory that is not loaded with the program. A picture of 466 x 466 pixels of 16 bits is 434 KB.

### Hand the panel whole frames

A display with a band sends its panel each piece as LVGL draws it. When drawing a frame takes longer than the panel takes to scan its memory, the pieces of one frame reach the glass over two or three scans, and whatever moves is seen torn. Give the display room for frames, `crui::kept_frames_for<screen> room;` and `display.keep_frames(room);`, where `screen` is the type of the display's band, so that the size is written once, and a panel that takes them: an object with `void operator()(crui::drawn_lines)` beside its other call. The display then puts each band into a frame of its own and calls the panel once when the frame is drawn, with the lines that changed. The panel decides when they go out: a panel with a scan pulse waits for it and sends them in one run.

The room holds two frames, which take turns: the panel may send one from a task of its own while LVGL draws the next. It must return from a call only when it no longer reads the frame of the call before. A frame that changes the whole screen, as a drag does, costs no copy beside the bands themselves; after a smaller change the display copies the lines the other frame lacks. A panel without the call gets its bands as before, and a screen needs no change.

### Stop drawing what nobody sees

`display.hide()` stops the drawing until `display.show()`. The trees, their states and their tasks stay. A window that is hidden or minimised tells its display so itself.

### Watch the heap

`app.heap()` says how much of LVGL's heap is in use, in bytes and in blocks. A test that some work keeps no block compares `blocks` before and after the work done again: the bytes in use move a little with how the free room is cut up, and the count of blocks does not. A block that grew where it lies shows in the bytes alone. [Targets](targets.md) gives what a screen and a task take on a microcontroller.

### Put LVGL's heap in a memory of your choosing

A chip with external RAM can keep LVGL's heap there and leave the internal RAM to radios and audio. Configure with `-DCPPREFLECTUI_PROGRAM_HEAP=ON`, declare the heap and give it to the application:

<!-- snippet: tests/program_heap.cpp heap -->
```cpp
// A board places it: [[gnu::section(".ext_ram.bss")]] on an ESP32-S3, a section of its linker script on an STM32.
constinit crui::lvgl_heap heap;
```

<!-- snippet: tests/program_heap.cpp start -->
```cpp
  crui::application app{{.heap = heap}};
```

- Its size is the one LVGL was built with, `CPPREFLECTUI_LVGL_HEAP_BYTES`. LVGL keeps no heap of its own, so you pay for one.
- It lives as long as the application: a variable of static storage.
- The memory must be ready before `main` makes the application. An external RAM that the program starts itself is started first.
- In such a build every program gives a heap: one that does not breaks a precondition of `crui::application`, and code that calls `lv_init` itself has none.

## What the compiler checks

A frame needs a size:

<!-- snippet: tests/fail/frame_without_size.cpp -->
```cpp
#include <crui/crui.hpp>
crui::frame<0, 240> frame;
```

<!-- message: frame_without_size -->
```text
error: static assertion failed: crui::frame<Width, Height>: both must be greater than 0
```

A source of the loop joins an application that outlives it:

<!-- snippet: tests/fail/loop_temporary_application.cpp -->
```cpp
#include <crui/crui.hpp>
struct source {
  void poll() {}
};
void run(source& s) { crui::in_loop<source> loop{crui::application{}, s}; }
```

<!-- message: loop_temporary_application -->
```text
tests/fail/loop_temporary_application.cpp:5:68: error: use of deleted function 'crui::in_loop<Source>::in_loop(crui::application&&, Source&) [with Source = source]': a source joins an application that outlives it: declare the application first, then the source
```

These stop the build too, each with a test of its own in `tests/fail/`:

- a band with no screen, or taller than its screen (`band_without_screen`, `band_taller_than_screen`);
- room for pictures with no size, or for fewer than two (`pictures_without_size`, `pictures_for_one_page`);
- room for frames with no size (`kept_frames_without_size`);
- a panel function of the wrong shape for a frame or a band (`display_frame_temporary_panel`, `display_band_panel_without_pixels`);
- a source of the loop without `poll()` (`loop_not_a_source`).

## What it costs

| Cost | What we know | Where it comes from |
|---|---|---|
| Processor time | 24 animated arcs drawn into a frame nobody saw took <!-- number: nightly_probes.visibility_visible_m|0 -->445<!-- /number --> M instructions a second. With the display hidden, nothing is marked for drawing, and they took <!-- number: nightly_probes.visibility_invalidation_off_m|0 -->14<!-- /number --> M. | [the nightly probes](https://github.com/CppReflectUI/CppReflectUI/blob/main/tools/metrics/probes.json) `visibility_visible` and `visibility_invalidation_off`, run <!-- number: nightly_probes.date -->2026-12-01<!-- /number --> |
| RAM | The frame or the band is the program's own memory, of the size its type gives, and so is the room for pictures and for whole frames (two screens). | [display.hpp](https://github.com/CppReflectUI/CppReflectUI/blob/main/include/crui/display.hpp), from the code |
| ROM | not measured yet | not measured yet |
| Stack | not measured yet | not measured yet |
| Compile time | not measured yet | not measured yet |

## Rules

<!-- rules: no-boilerplate-8 fast-run-8 -->
- [`no-boilerplate-8`](rules.md#no-boilerplate-8): Start the program with `crui::application`, take the screen from a `crui::display`, and end `main` with `return app.run();`.
- [`fast-run-8`](rules.md#fast-run-8): When nobody sees the screen, say so with `display.hide()`: a display that is not visible draws nothing until it is shown again.
<!-- rules: end -->

## Limits

- The first source of the loop that can wait owns the wait, so a second window's events are read at the next step.

What is planned is on the [status page](https://cppreflectui.github.io/status.html).

## Names

`<crui/crui.hpp>` declares `crui::application`, `crui::display`, `crui::frame`, `crui::band`, `crui::pictures`, `crui::placed_picture`, `crui::picture_panel`, `crui::kept_frames`, `crui::kept_frames_for`, `crui::pictures_for`, `crui::screen_memory`, `crui::drawn_lines`, `crui::whole_frame_panel`, `crui::area` and `crui::in_loop`, as [headers.json](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/reference/headers.json) lists them; `<crui/host.hpp>` declares `crui::host`. The widgets and properties of a screen are in the reference data: [lvgl-v9.6.1.json](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/reference/lvgl-v9.6.1.json).
