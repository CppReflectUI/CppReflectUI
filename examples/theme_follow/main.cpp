// A display that follows a state: Signal's day and dark, flipped by a row of the screen.
// docs/themes.md walks through this file.
//
//   theme_follow    writes theme_follow_day.png and theme_follow_dark.png

#include <crui/crui.hpp>
#include <crui/png.hpp>
#include <crui/signal.hpp>

using namespace crui::units;

//! [themes]
// The looks that the display changes between: the compiler checks with each that every text can be read.
template <>
inline constexpr auto crui::display_themes<crui::override> =
  crui::themes_of<crui::signal::day, crui::signal::dark>;
//! [themes]

namespace {

//! [mode]
constinit crui::state mode{crui::signal::mode::day};
//! [mode]

//! [tree]
constexpr auto service = crui::column(
  {.size = {320 * px, 240 * px}}, crui::label({.text = "Service"}),
  crui::row(
    crui::label({.text = "Display"}), crui::dropdown({
                                        .options  = crui::options_of<crui::signal::mode>,
                                        .selected = crui::bind(mode),
                                        .size     = {130 * px, 48 * px},
                                      })
  ),
  crui::button({.id = "start"}, crui::label({.text = "Start"})),
  crui::arc({.id = "ring", .size = {80 * px, 80 * px}, .value = 60})
);
//! [tree]

constinit crui::frame<320, 240> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  //! [follow]
  display.follow(mode, {crui::signal::day, crui::signal::dark});  // day first, as the enum has it
  //! [follow]
  auto root = crui::mount<service>(display.screen());
  if (!root) return 1;
  app.step();
  if (!crui::write_png(display.screen(), "theme_follow_day.png")) return 2;
  //! [flip]
  mode = crui::signal::mode::dark;  // every widget of the display changes in place
  //! [flip]
  app.step();
  return crui::write_png(display.screen(), "theme_follow_dark.png") ? 0 : 3;
}
