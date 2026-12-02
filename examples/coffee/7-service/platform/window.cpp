// coffee_7_window: the coffee machine in a window, the only file that knows the platform. It
// needs SDL2 (cmake -DCPPREFLECTUI_BUILD_WINDOW_EXAMPLES=ON).
// editor-check: skip, it needs SDL2, which the window examples find in CMake

#include "../shell.hpp"
#include "../state.hpp"

#include <crui/host.hpp>
#include <crui/crui.hpp>
#include <crui/pointer.hpp>
#include <crui/signal.hpp>
#include <sdl_window.hpp>

namespace {

constinit crui::frame<coffee::width, coffee::height> frame;

}  // namespace

int main() {
  crui::application app{crui::host};
  platform::sdl_window window{app, "coffee", frame};
  if (!window) return 1;
  crui::display display{app, frame, window, crui::signal::day};
  display.follow(coffee::mode, {crui::signal::day, crui::signal::dark});
  crui::pointer mouse{display, window};
  if (!coffee::start(display.screen())) return 2;
  return app.run();  // until the window is closed
}
