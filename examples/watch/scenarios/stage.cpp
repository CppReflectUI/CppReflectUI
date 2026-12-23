// The fingers, the bezel and the eyes of the watch's scenarios, and how a journey starts.

#include "scenarios.hpp"

#include "../screens/apps.hpp"
#include "../screens/pages.hpp"
#include "../town.hpp"

#include <crui/png.hpp>

#include <string>
#include <utility>

namespace watch::scenarios {

namespace {

// A long press: the finger stays down past the 400 ms that LVGL and the map take a press for long.
constexpr crui::duration held_long = 600 * ms;
// More steps of the bezel than the launcher has applications.
constexpr int all_the_way_back = -100;

}  // namespace

crui::task<> drag(stage on, stroke how) {
  on.finger.press(how.from);
  co_await crui::sleep(one_read);
  for (int i = 1; i <= how.moves; ++i) {
    on.finger.move(
      {how.from.x + how.across_by * i * a_way_a_read, how.from.y + how.down_by * i * a_way_a_read}
    );
    co_await crui::sleep(reads_of(how.pace));
  }
  on.finger.release();
  co_await crui::sleep(how.after);
}

crui::task<> tap(stage on, crui::point at) {
  on.finger.press(at);
  co_await crui::sleep(one_read);
  on.finger.release();
  co_await crui::sleep(settled);
}

crui::task<> swipe(stage on, int way, crui::duration after) {
  co_await drag(on, {.from = centre, .across_by = way, .after = after});
}

crui::task<> pull_down(stage on, crui::duration after) {
  co_await drag(on, {.from = at_the_top, .down_by = 1, .after = after});
}

crui::task<> pull_up(stage on, crui::duration after) {
  co_await drag(on, {.from = at_the_bottom, .down_by = -1, .after = after});
}

crui::task<> press_long(stage on, crui::point at) {
  on.finger.press(at);
  co_await crui::sleep(held_long);
  on.finger.release();
  co_await crui::sleep(settled);
}

crui::task<> press_the_bezel(stage on) {
  on.knob.press();
  co_await crui::sleep(reads_of(2));
  on.knob.release();
  co_await crui::sleep(settled);
}

crui::task<> turn(stage on, int steps, crui::duration after) {
  on.knob.turn(crui::counter{steps});
  co_await crui::sleep(after);
}

bool shows(stage on, std::string_view text) {
  return static_cast<bool>(crui::widget_with_text(on.display, text));
}

crui::task<> tap_on(crui::scenario& s, stage on, std::string_view text) {
  const crui::obj label = crui::widget_with_text(on.display, text);
  if (!label) {
    const std::string missing = "The screen shows " + std::string{text};
    s.expect(missing, false);
    co_return;
  }
  const crui::area where = crui::track<2>{label}.first().where;
  co_await tap(on, {where.x + where.width / 2, where.y + where.height / 2});
}

picture picture_of(stage on) {
  auto file = crui::encode_png(on.display.screen());
  return file ? std::move(*file) : picture{};
}

bool same(const picture& a, const picture& b) { return !a.empty() && a == b; }

bool differ(const picture& a, const picture& b) { return !a.empty() && !b.empty() && a != b; }

crui::task<> start_at_the_face(crui::scenario& s, stage on) {
  s.step("Look at the watch face");
  show_the_face();
  co_await crui::sleep(settled);
  s.expect("The face shows the date and the time", shows(on, date.get()) && shows(on, clock.get()));
}

crui::task<> open_the_launcher(crui::scenario& s, stage on, int further) {
  co_await start_at_the_face(s, on);
  s.step("Swipe up from the bottom edge and turn the bezel back to the first application");
  co_await pull_up(on);
  co_await turn(on, all_the_way_back, at_rest);
  if (further != 0) co_await turn(on, further, at_rest);
  s.expect("The watch shows the applications", nav.current() == screen::applications);
}

crui::task<> open_the_map(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on, map);
  s.step("Press the bezel on the map's tile, with a place told");
  co_await press_the_bezel(on);
  set_map_home(point_of(shown_latitude, shown_longitude, shown_zoom));
  set_map_signal({.heard = 9, .fix = true});
  co_await crui::sleep(at_rest);
  on.write_the_tiles();
  co_await crui::sleep(settled);
  s.expect("The map is on the screen", nav.current() == screen::map);
}

}  // namespace watch::scenarios
