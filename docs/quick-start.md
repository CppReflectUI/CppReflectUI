# Quick start

A speedometer for a 320 x 240 screen, in one short file. It shows the three ideas of CppReflectUI: a screen is a tree, a value is typed, and widgets follow a value.

![The finished screen: a title, a dial at half its range with "120 km/h" inside it, and a Reset button](media/quick-start.png)

You need no display and no board. The program draws into memory and writes a PNG file.

## The program

This is all of `main.cpp`, in three parts.

**A value.** `crui::state` holds a value that widgets follow. The speed has a unit, so `speed = 3 * m` does not compile.

<!-- snippet: examples/quick_start/main.cpp state -->
```cpp
constinit crui::state speed{0 * km / h};

void reset() { speed = 0 * km / h; }
```

**A screen.** It is a tree, written as one constant. Each widget takes its properties in braces, then its children. `crui::bind(speed)` ties a property to the value.

<!-- snippet: examples/quick_start/main.cpp tree -->
```cpp
constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {320 * px, 240 * px}},
  crui::label({.text = "Speed"}),
  crui::arc(
    {
      .range = {0, 240},
      .size  = {120 * px, 120 * px},
      .value = crui::bind(speed),
    },
    crui::label({.align = "center", .text = crui::bind(speed)})
  ),
  crui::button({.on_clicked = &reset}, crui::label({.text = "Reset"}))
);
```

**A look.** Signal is a theme that comes with CppReflectUI. Named here, it is the look of the display, and the compiler checks with it that every text can be read.

<!-- snippet: examples/quick_start/main.cpp theme -->
```cpp
// The look of the program: the compiler checks with it that every text can be read.
template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark>;
```

**A main.** Two objects start LVGL and give it a display. `crui::mount` creates the widgets.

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

Above them go the includes and two `using` lines for the units. `<crui/all.hpp>` is the whole library; a program that wants a shorter build includes `<crui/crui.hpp>` and the headers of what it uses ([Which header](which-header.md)):

```cpp
#include <crui/all.hpp>
#include <crui/png.hpp>
#include <crui/signal.hpp>

#include <mp-units/systems/si.h>

using namespace crui::units;
using namespace mp_units::si::unit_symbols;
```

The whole file is [examples/quick_start/main.cpp](../examples/quick_start/main.cpp).

## Build and run

You need GCC 16.2 or newer, CMake 3.30 and Ninja. There are three ways to get them.

- **The template.** [cppreflectui-template](https://github.com/CppReflectUI/CppReflectUI-template) on GitHub holds this program, set up for a dev container and for CI. Use it as a template and open it in a dev container.
- **The image.** `ghcr.io/cppreflectui/cppreflectui-toolchain:16` has GCC 16.2, CMake, Ninja, ccache and git, for amd64 and arm64: `docker run --rm -it -v "$PWD":/w -w /w ghcr.io/cppreflectui/cppreflectui-toolchain:16 bash`.
- **macOS.** `brew install gcc cmake ninja`.

Do not put CppReflectUI's headers into a precompiled header, which CMake's `target_precompile_headers` does. With GCC 16.2 a precompiled header silently drops the precondition checks of templates ([GCC bug 128909](https://gcc.gnu.org/bugzilla/show_bug.cgi?id=128909)).

Put this `CMakeLists.txt` next to `main.cpp`:

<!-- snippet: examples/quick_start/CMakeLists.txt -->
```cmake
cmake_minimum_required(VERSION 3.30)
project(quick_start LANGUAGES C CXX)

include(FetchContent)
set(CPPREFLECTUI_UNITS ON)  # CppReflectUI brings mp-units, for values with a unit
FetchContent_Declare(cppreflectui GIT_REPOSITORY https://github.com/CppReflectUI/CppReflectUI GIT_TAG main)
FetchContent_MakeAvailable(cppreflectui)

add_executable(quick_start main.cpp)
target_link_libraries(quick_start PRIVATE cppreflectui::cppreflectui)
```

`CPPREFLECTUI_UNITS` makes CppReflectUI fetch [mp-units](https://github.com/mpusz/mp-units), the library behind `120 * km / h`. Pin a release tag or a commit of CppReflectUI instead of `main` for a product.

Then:

```sh
cmake -B build -G Ninja -DCMAKE_C_COMPILER=gcc-16 -DCMAKE_CXX_COMPILER=g++-16
cmake --build build
cd build && ./quick_start
```

In the container, leave the two `-D` options out. The first build takes a minute or two, because it compiles LVGL. Then open `quick_start.png`.

## What you just used

| Idea | In the program | It gives you |
|---|---|---|
| The tree | `constexpr auto ui = crui::column({...}, children...)` | The compiler reads the screen. A wrong property or a missing unit stops the build. |
| Typed values | `120 * km / h`, `320 * px` | A length is not a speed, and a number is not a length. |
| State and binding | `crui::state`, `crui::bind(speed)` | Change the value; the dial and the text follow. |
| Names, not C | `.align = "center"` | An LVGL value is its name in quotes. A wrong name lists the right ones. |
| A theme | `crui::signal::dark` | One look for every widget. The screen has no style in it. |
| Objects own things | `crui::application`, `crui::display`, `root` | Nothing to shut down or delete by hand. |

## Try a mistake

Give the title a width without a unit: `crui::label({.text = "Speed", .width = 120})`. The build stops and says what the property takes:

```text
error: static assertion failed: crui: wrong value for this property. It takes a width or x
(120 * crui::px, 50 * crui::pct or crui::size_content, not a vertical length). You gave int.
```

## If you come from another framework

| You know | In CppReflectUI |
|---|---|
| A QML or Slint document | The `constexpr` tree. It is C++: no second language, no code generator |
| A property binding | `crui::bind(state)` |
| A signal handler or callback | `.on_clicked = &reset`, or a coroutine that waits for the event |
| `QApplication` and `exec()` | `crui::application` and `run()` |

## Where next

- [Themes](themes.md) shows Signal's other form, and how to make a theme of your own.
- The [README](../README.md) shows the main features in short, and links the page of each.
- [examples](../examples/README.md) holds LVGL's own examples, rewritten with CppReflectUI.
- [Coming from Qt Quick](from-qt.md), [Slint](from-slint.md) and [TouchGFX](from-touchgfx.md) give the steps of a port and the decisions you must make.
- [Port walkthrough: the Slint printer panel](port-slint-printer.md) shows a whole application ported, with its pictures and code.
- [Port LVGL's own examples](port-lvgl-examples.md) shows how a port is compared with the C original, pixel for pixel.
