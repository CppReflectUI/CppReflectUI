// Two fingers on the map: a pinch sizes it and a twist turns it.

#include "scenarios.hpp"

#include "../screens/pages.hpp"

#include <cmath>
#include <cstdlib>
#include <numbers>

namespace watch::scenarios {

namespace {

// Two fingers lie on a line through the middle of the face, each `half` their distance from it.
constexpr int near_together   = tok.size.target->raw() / 2;
constexpr int far_apart       = 2 * near_together;        // twice as far: twice the size
constexpr int over_half       = near_together * 8 / 5;    // 0.68 of a zoom: the map glides on
constexpr int under_half      = near_together * 13 / 10;  // 0.38 of a zoom: the map glides back
constexpr int two_reads       = 12;                       // of one move of two fingers
constexpr int quarter         = 90;                       // degrees
constexpr int about_a_quarter = 10;  // a way aside of less than a tenth: within 6 degrees

struct two_points {
  crui::point first;
  crui::point second;
};

// Where the two fingers stand when the line between them has turned by `degrees`, clockwise.
two_points apart_by(int half, int degrees) {
  const double angle = degrees * std::numbers::pi / 180.0;
  const auto x       = static_cast<int>(std::lround(half * std::cos(angle)));
  const auto y       = static_cast<int>(std::lround(half * std::sin(angle)));
  return {
    .first  = {across / 2 - x, across / 2 - y},
    .second = {across / 2 + x, across / 2 + y},
  };
}

// The bezel by `steps`, and the tiles of what the map then shows.
crui::task<> turn_to(stage on, int steps) {
  co_await turn(on, steps, at_rest);
  on.write_the_tiles();
  co_await crui::sleep(settled);
}

// Both fingers land, go from `from` to `to` apart while the line between them turns by `degrees`, and
// lift. The map comes to rest, and the platform writes the tiles of what it shows.
crui::task<> two_fingers(stage on, int from, int to, int degrees) {
  two_points at = apart_by(from, 0);
  on.panel.press(0, at.first);
  on.panel.press(1, at.second);
  co_await crui::sleep(one_read);
  for (int i = 1; i <= two_reads; ++i) {
    at = apart_by(from + (to - from) * i / two_reads, degrees * i / two_reads);
    on.panel.move(0, at.first);
    on.panel.move(1, at.second);
    co_await crui::sleep(one_read);
  }
  on.panel.release(0);
  on.panel.release(1);
  co_await turn_to(on, 0);
}

struct pinch {
  int from;
  int to;
  int zooms;
  std::string_view says;
};

// A pinch rests `zooms` nearer, about the middle of the face. The bezel shows the same there, and
// turns the map back.
crui::task<> pinch_and_back(crui::scenario& s, stage on, pinch asked) {
  const map_point home = map_centre();
  const picture before = picture_of(on);
  s.step(asked.says);
  co_await two_fingers(on, asked.from, asked.to, 0);
  s.expect("The map rests at that zoom", map_centre() == at_zoom(home, home.zoom + asked.zooms));
  const picture pinched = picture_of(on);
  if (asked.zooms == 0) {
    s.expect("It shows what it showed before", same(pinched, before));
    co_return;
  }
  co_await turn_to(on, -asked.zooms);
  s.expect("The bezel takes it back", map_centre() == home);
  co_await turn_to(on, asked.zooms);
  s.expect("And shows there what the pinch showed", same(picture_of(on), pinched));
  co_await turn_to(on, -asked.zooms);
}

crui::task<> a_pinch_sizes_the_map(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  co_await turn_to(on, 0);
  constexpr pinch pinches[]{
    {near_together, far_apart, 1, "Spread two fingers to twice as far apart"},
    {far_apart, near_together, -1, "Bring two fingers to half as far apart"},
    {near_together, over_half, 1, "Spread them a little past half a zoom"},
    {near_together, under_half, 0, "Spread them short of half a zoom"},
  };
  for (const pinch& each : pinches) co_await pinch_and_back(s, on, each);
  s.done();
}

crui::task<> a_twist_turns_the_map(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  co_await turn_to(on, 0);
  const map_point home = map_centre();
  const picture north  = picture_of(on);
  s.step("Turn two fingers by a quarter, clockwise");
  co_await two_fingers(on, far_apart, far_apart, quarter);
  s.expect("The zoom and the middle are kept", map_centre() == home);
  const picture turned = picture_of(on);
  s.expect("The map is drawn turned", differ(turned, north));
  s.step("Leave the map and open it again");
  co_await pull_up(on);
  co_await pull_up(on);
  s.expect("The watch shows the applications", current.get() == screen::applications);
  co_await press_the_bezel(on);
  s.expect("It draws what it drew", current.get() == screen::map && same(picture_of(on), turned));
  s.step("Drag a finger to the right");
  co_await drag(on, {.from = centre, .across_by = 1, .pace = slow});
  const map_point to = map_centre();
  const auto south   = to.y - home.y;
  s.expect(
    "The middle of the face moved to the south",
    south > near_together && std::abs(to.x - home.x) * about_a_quarter < south
  );
  s.step("Choose HERE, then NORTH");
  co_await press_long(on, centre);
  co_await tap_on(s, on, "HERE");
  co_await press_long(on, centre);
  co_await tap_on(s, on, "NORTH");
  co_await crui::sleep(at_rest);
  s.expect("North is up again, as at first", same(picture_of(on), north));
  s.done();
}

constexpr entry journeys[] = {
  {"map_pinch", "A pinch sizes the map", &a_pinch_sizes_the_map},
  {"map_twist", "A twist turns the map", &a_twist_turns_the_map},
};

}  // namespace

std::span<const entry> map_finger_scenarios() { return journeys; }

}  // namespace watch::scenarios
