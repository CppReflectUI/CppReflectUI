// The fingers, the bezel and the eyes of the watch's scenarios, and how a journey starts.

#include "scenarios.hpp"

#include "../calendar.hpp"
#include "../messages.hpp"
#include "../screens/apps.hpp"
#include "../screens/pages.hpp"
#include "../town.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <span>
#include <string>
#include <utility>

namespace watch::scenarios {

namespace {

// A long press: the finger stays down past the 400 ms that LVGL and the map take a press for long.
constexpr crui::duration held_long = 600 * ms;
// More steps of the bezel than the launcher has applications.
constexpr int all_the_way_back = -100;
// What a journey prints when the display did not come to rest in time. It is no line of a scenario, so a
// report passes it by, and a run that keeps its device's lines has it.
constexpr char unsettled[] = "UNSETTLED the display did not come to rest";

// The relative luminance of a pixel of RGB565, from 0 to 1 (WCAG 2.2, "relative luminance").
double luminance_of(int packed) {
  const auto linear = [packed](int low_bit, int most) {
    const double c = (packed >> low_bit & most) / static_cast<double>(most);
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
  };
  return 0.2126 * linear(11, 31) + 0.7152 * linear(5, 63) + 0.0722 * linear(0, 31);
}

}  // namespace

int contrast_in_tenths(stage on, crui::area where) {
  double darkest  = 1;
  double lightest = 0;
  for (int y = where.y; y < where.y + where.height; ++y)
    for (int x = where.x; x < where.x + where.width; ++x) {
      const double one = luminance_of(on.pixel({x, y}));
      darkest          = std::min(darkest, one);
      lightest         = std::max(lightest, one);
    }
  constexpr double flare = 0.05;  // WCAG's allowance for light the screen reflects
  return static_cast<int>(10 * (lightest + flare) / (darkest + flare));
}

crui::task<> come_to_rest(stage on, crui::duration after) {
  co_await crui::sleep(after);
  if (after.ms < settled.ms) co_return;
  // The expectation that follows says what the screen shows then; the line says that the wait ran out.
  // Empty without memory for its frame, and an empty task is not awaited.
  const crui::task<bool> wait = crui::settled(on.display);
  if (!wait || !co_await wait) std::puts(unsettled);
}

crui::task<> drag(stage on, stroke how) {
  co_await crui::drag(on.finger, way_of(how));
  co_await come_to_rest(on, how.after);
}

crui::task<> tap(stage on, crui::point at) {
  co_await crui::tap(on.finger, at);
  co_await come_to_rest(on);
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
  co_await crui::press_and_hold(on.finger, at, held_long);
  co_await come_to_rest(on);
}

crui::task<> press_the_bezel(stage on) {
  on.knob.press();
  co_await crui::sleep(reads_of(2));
  on.knob.release();
  co_await come_to_rest(on);
}

crui::task<> turn(stage on, int steps, crui::duration after) {
  on.knob.turn(crui::counter{steps});
  co_await come_to_rest(on, after);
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
  co_await tap(on, crui::middle(label));
}

// The hash FNV-1a of 64 bits (Fowler, Noll and Vo): its offset basis and its prime.
constexpr std::uint64_t sum_of_nothing = 14695981039346656037U;
constexpr std::uint64_t sum_prime      = 1099511628211U;

picture picture_of(stage on) {
  const std::span<const std::byte> pixels = on.shown();
  if (pixels.empty()) return std::nullopt;
  std::uint64_t sum = sum_of_nothing;
  for (const std::byte one : pixels) sum = (sum ^ std::to_integer<std::uint64_t>(one)) * sum_prime;
  return sum;
}

bool same(const picture& a, const picture& b) { return a && a == b; }

bool differ(const picture& a, const picture& b) { return a && b && a != b; }

bool start_the_watch(crui::obj screen) {
  if (!watch::start(screen)) return false;
  receive_samples();
  set_sample_weather();
  set_sample_day();
  set_sample_calendar();
  return true;
}

crui::task<> start_at_the_face(crui::scenario& s, stage on) {
  s.step("Look at the watch face");
  show_the_face();
  co_await come_to_rest(on);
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
  s.step("Press the bezel on the map's tile");
  co_await press_the_bezel(on);
  set_map_home(point_of(shown_latitude, shown_longitude, shown_zoom));
  set_map_signal({.heard = 9, .fix = true});
  co_await crui::sleep(at_rest);
  on.write_the_tiles();
  co_await come_to_rest(on);
  s.expect("The map is on the screen", nav.current() == screen::map);
}

}  // namespace watch::scenarios
