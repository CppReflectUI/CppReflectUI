// An application of examples/wasm in a desktop window. It needs SDL2: cmake -DCPPREFLECTUI_BUILD_WINDOW_EXAMPLES=ON.
// editor-check: skip, it needs SDL2, and includes app.hpp from the directory of the application it is built with
//
// The same application runs in the browser (examples/wasm/platform.cpp) and here: each platform
// gives it an crui::display and an crui::pointer. Here the platform is sdl_window, a window that
// shows the frame, with a mouse that feeds the pointer. docs/input.md shows this file.

#include "app.hpp"  // the application: counter/app.hpp or bounce/app.hpp, by the include path

#include <crui/host.hpp>
#include <crui/pointer.hpp>
#include <sdl_window.hpp>

namespace {

constinit crui::frame<app::width, app::height> frame;

}  // namespace

//! [main]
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
//! [main]
