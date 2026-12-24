// Screens with a history: crui::navigator holds the screen a small device shows and the ones it
// goes back to. One gesture leads back from every screen, also from one that nobody asked for, and a
// screen that leaves the history cleans up.

#include <crui/crui.hpp>
#include <crui/navigator.hpp>
#include <crui/pointer.hpp>
#include <crui/shown.hpp>

using namespace crui::units;

namespace {

//! [navigator]
enum class screen { menu, torch, message, home };
constinit crui::navigator nav{screen::home};  // the screen that is always underneath
//! [navigator]

constinit crui::state lit{false};

constexpr auto home = crui::column(
  crui::label({.text = "10:09"}),
  crui::button(
    {.size = {96 * px, 48 * px}, .on_clicked = [] { nav.go(screen::menu); }},
    crui::label({.align = "center", .text = "Menu"})
  )
);

//! [open]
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
//! [open]

constexpr auto message = crui::column(
  crui::label({.text = "See you at ten"}),
  crui::button(
    {.size = {96 * px, 48 * px}, .on_clicked = [] { nav.back(); }},
    crui::label({.align = "center", .text = "Close"})
  )
);

//! [torch]
constexpr auto torch = crui::column(crui::label({.text = "Torch"}));
void light(crui::held<torch>) { lit = true; }
void put_out() { lit = false; }  // when the torch leaves the history, however it leaves
//! [torch]

//! [shown]
constexpr auto ui = crui::group(
  crui::shown(
    nav,
    {.back = crui::swipe_from("bottom", 24 * px), .on_back_at_home = [] { nav.go(screen::menu); }},
    crui::is<screen::home>(home), crui::is<screen::menu>(menu), crui::is<screen::message>(message),
    crui::is<screen::torch>(torch, {.on_shown = &light, .on_left = &put_out})
  )
);
//! [shown]

//! [follow]
// What follows the navigator reads the screen as it reads a state.
constinit crui::computed at_home{[](screen s) { return s == screen::home; }, nav};
//! [follow]

constinit crui::frame<320, 240> frame;

// A finger that swipes up from the middle of the bottom edge.
void swipe_up(crui::application& app, crui::pointer<>& finger) {
  const auto wait = [&app] {
    app.advance(40 * ms), app.step();
  };
  finger.press({160, 230});
  wait();
  for (int y = 210; y > 100; y -= 20) finger.move({160, y}), wait();
  finger.release();
  wait();
}

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  crui::pointer finger{display};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  app.step();  // the first frame

  swipe_up(app, finger);  // on the home screen the gesture is the program's: it opens the menu
  if (nav.current() != screen::menu || at_home.get()) return 2;
  nav.replace(screen::torch);
  crui::settle();
  receive();
  crui::settle();
  if (!lit.get()) return 3;  // the torch lies under the message
  withdraw();
  if (nav.current() != screen::torch) return 4;
  swipe_up(app, finger);  // not the menu: the torch took its place
  crui::settle();
  return nav.current() == screen::home && !lit.get() ? 0 : 5;
}
