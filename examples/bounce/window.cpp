// bounce: the bouncing ball of scene.hpp in a window. It needs SDL2 (cmake -DCPPREFLECTUI_BUILD_WINDOW_EXAMPLES=ON).
// editor-check: skip, it needs SDL2, which the window examples find in CMake

#include "scene.hpp"

#include <crui/host.hpp>
#include <crui/pointer.hpp>
#include <sdl_window.hpp>

namespace {
constinit crui::frame<bounce::screen_width, bounce::screen_height> frame;
constinit crui::mounted<bounce::scene> page;
}  // namespace

int main() {
  crui::application app{crui::host};
  platform::sdl_window window{app, "bounce", frame};
  if (!window) return 1;
  crui::display display{app, frame, window};
  crui::pointer mouse{display, window};
  if (!bounce::start(page, display.screen())) return 2;
  return app.run();  // until the window is closed
}
