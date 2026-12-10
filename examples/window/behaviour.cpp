// What the SDL window does when it is closed, hidden and shown, and when its wheel turns, run
// with SDL's dummy video driver: a test of examples/platform/sdl_window.hpp, built with the window examples.
// editor-check: skip, it needs SDL2, which the window examples find in CMake

#include <crui/crui.hpp>
#include <crui/encoder.hpp>
#include <crui/pointer.hpp>
#include <sdl_window.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace {

using namespace crui::units;

constinit crui::frame<160, 120> frame;
int turned_by = 0;
void turned(crui::counter steps) { turned_by += steps.value; }
int clicks = 0;
void clicked() { ++clicks; }

constexpr auto ui = crui::column(
  {.size = {160 * px, 120 * px}}, crui::label({.id = "text", .text = "Window"}),
  crui::button({.id = "go", .on_clicked = &clicked}),
  crui::box({.id = "ring", .size = {20 * px, 20 * px}, .on_turned = &turned})
);

int failures = 0;
void check(bool ok, int line) {
  if (ok) return;
  ++failures;
  std::printf("behaviour.cpp:%d: check failed\n", line);
}

void request_close() {
  SDL_Event e{};
  e.type = SDL_QUIT;
  SDL_PushEvent(&e);
}

platform::close hide_it() { return platform::close::hide; }
platform::close keep_it() { return platform::close::ignore; }

// A close request the program ignores changes nothing; one it turns into hiding keeps the
// tree and its state, and the window shows them again.
template <class Window, class Root>
void close_taken(crui::application& app, Window& window, crui::display& display, Root& root) {
  window.on_close(&keep_it);
  request_close();
  app.step();
  check(window.shown() && display.visible(), __LINE__);
  window.on_close(&hide_it);
  request_close();
  app.step();
  check(!window.shown() && !display.visible() && root->root(), __LINE__);
  window.show();
  check(
    window.shown() && display.visible() &&
      root->template get<"text">().template get<"text">() != nullptr,
    __LINE__
  );
}

void turn_wheel(float notches) {
  SDL_Event e{};
  e.type           = SDL_MOUSEWHEEL;
  e.wheel.preciseY = notches;
  e.wheel.y        = static_cast<std::int32_t>(notches);
  SDL_PushEvent(&e);
}

void middle_button(std::uint32_t type) {
  SDL_Event e{};
  e.type          = type;
  e.button.button = SDL_BUTTON_MIDDLE;
  SDL_PushEvent(&e);
}

// A notch towards the user is a step clockwise, a notch away one back, and the middle button is
// the encoder's button: it clicks the focused widget. Parts of a notch, which a trackpad sends,
// are not pushed here: sdl2-compat drops the fraction of a pushed event.
void the_wheel_turns_the_encoder(crui::application& app) {
  turn_wheel(-2.0F);
  app.step();
  check(turned_by == 2, __LINE__);
  turn_wheel(1.0F);
  app.step();
  check(turned_by == 1, __LINE__);

  // The button is the only widget in the focus order, so it has the focus.
  middle_button(SDL_MOUSEBUTTONDOWN), middle_button(SDL_MOUSEBUTTONUP);
  app.step();
  check(clicks == 1, __LINE__);
}

// display.hide() and display.show() ask the window to hide and show itself.
template <class Window>
void display_asks_the_window(Window& window, crui::display& display) {
  display.hide();
  check(!window.shown() && !display.visible(), __LINE__);
  display.show();
  check(window.shown() && display.visible(), __LINE__);
}

}  // namespace

int main() {
  setenv("SDL_VIDEODRIVER", "dummy", 0);
  crui::application app;
  platform::sdl_window window{app, "behaviour", frame};
  if (!window) return 1;
  crui::display display{app, frame, window};
  crui::pointer mouse{display, window};
  crui::encoder wheel{display, window};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 2;
  app.advance(40 * ms), app.step();

  the_wheel_turns_the_encoder(app);
  close_taken(app, window, display, root);
  display_asks_the_window(window, display);

  // By default a close request ends run().
  window.on_close(nullptr);
  request_close();
  check(app.run() == 0, __LINE__);

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
