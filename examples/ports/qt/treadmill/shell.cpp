// The window of the panel: where the main screen is shown, where the splash screen is shown over
// it, and what changes the main screen when the look changes.

#include "pages.hpp"
#include "shell.hpp"
#include "state.hpp"
#include "ui.hpp"

namespace treadmill {
namespace {

constexpr auto ui = crui::group(
  {.size = {screen_width * px, screen_height * px}},
  crui::group({.id = "main", .size = {screen_width * px, screen_height * px}}),
  crui::group({.id = "splash", .size = {screen_width * px, screen_height * px}})
);

constexpr crui::duration splash_time = 5000 * ms;
constexpr crui::duration hand_over =
  1 * ms;  // a page is not deleted inside the click that asked for it

constexpr make_page main_maker(look l) {
  switch (l) {
    case look::light:
      return &mount_main_light;
    case look::dark:
      return &mount_main_dark;
    case look::sporty:
      return &mount_main_sporty;
  }
  return &mount_main_light;
}

crui::owned<crui::obj> main_page;
crui::owned<crui::obj> splash_page;

// The look is a state. A new look is a new tree of the same screen, built after the click.
crui::task<> follow_look(crui::obj host) {
  main_page = main_maker(active_look.get())(host);
  for (;;) {
    co_await crui::changed(active_look);
    co_await crui::sleep(hand_over);
    main_page.reset();
    main_page = main_maker(active_look.get())(host);
  }
}

crui::task<> remove_splash(crui::obj host) {
  splash_page = mount_splash(host);
  co_await crui::sleep(splash_time);
  splash_page.reset();
  host.set({.hidden = true});
}

}  // namespace

bool start(crui::obj screen) {
  static auto window = crui::mount<ui>(screen);
  if (!window) return false;
  crui::spawn(follow_look(window->get<"main">()), window->get<"main">());
  crui::spawn(remove_splash(window->get<"splash">()), window->get<"splash">());
  // The workout clock and the automatic mode belong to the program, not to a screen: they
  // run as long as it does, so they have no owner.
  crui::spawn(run_clock());
  crui::spawn(run_auto());
  return start_readouts();
}

}  // namespace treadmill
