// The launcher under a finger: it rests, it drags, it taps.

#include "scenarios.hpp"

#include "../screens/apps.hpp"

namespace watch::scenarios {

namespace {

constexpr int middle = across / 2;

// The tile beside the one at the centre: the centre itself belongs to the button of the choice.
constexpr crui::point beside_it{middle + pitch, middle};

// A finger is read every 20 ms and goes 10 px in a read: half a metre of glass in a second.
constexpr crui::duration read_time = 20 * ms;
constexpr int a_read               = 10;
// The reads of a drag: 80 px, most of the way to the next tile.
constexpr int reads = 8;
constexpr int a_way = reads * a_read;

// What LVGL lets a finger move before it calls the press a drag.
constexpr int slack = 10;

// A wearer who thinks before moving.
constexpr crui::duration a_long_rest = 3000 * ms;
// A finger that stops before it leaves gives the grid no speed to carry on with.
constexpr crui::duration a_rest = 200 * ms;

// The finger, down already, goes `across_by` and `down_by` of a read at each read.
crui::task<> glide(stage on, crui::point from, int across_by, int down_by) {
  for (int i = 1; i <= reads; ++i) {
    on.finger.move({from.x + i * across_by * a_read, from.y + i * down_by * a_read});
    co_await crui::sleep(read_time);
  }
}

constexpr int magnitude(int way) { return way < 0 ? -way : way; }

constexpr int middle_x(const crui::area& a) { return a.x + a.width / 2; }

crui::task<> a_resting_finger_moves_nothing(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on);
  crui::track tile{crui::widget_at(on.display, beside_it)};
  s.step("Rest a finger on a tile for three seconds");
  on.finger.press(beside_it);
  co_await crui::sleep(a_long_rest);
  s.expect("The tile has not moved", tile.still());
  s.expect("The watch still shows the applications", nav.current() == screen::applications);
  s.step("Move the finger to the left");
  co_await glide(on, beside_it, -1, 0);
  s.expect("The tile went left", tile.moved().x < 0);
  s.expect("It kept up with the finger", tile.moved().x <= -(a_way - slack));
  s.step("Lift the finger");
  on.finger.release();
  co_await crui::sleep(at_rest);
  s.done();
}

crui::task<> the_grid_follows_the_finger(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on);
  crui::track tile{crui::widget_at(on.display, beside_it)};
  s.step("Drag a tile to the left");
  on.finger.press(beside_it);
  co_await crui::sleep(read_time);
  co_await glide(on, beside_it, -1, 0);
  s.measure("the tile's way", tile.moved().x, "px");
  s.measure("its longest step", tile.longest_step().x, "px");
  s.expect("The tile is under the finger", magnitude(tile.moved().x + a_way) <= slack);
  s.expect("It never went back", tile.one_way());
  s.expect("It did not jump", tile.longest_step().x <= slack + a_read);
  s.expect("It stayed in its row", tile.moved().y == 0);
  s.step("Hold the finger still");
  tile.restart();
  co_await crui::sleep(at_rest);
  s.expect("The tile waits under it", tile.still());
  s.step("Lift the finger");
  on.finger.release();
  co_await crui::sleep(at_rest);
  s.expect("The grid came to rest without a jump", tile.longest_step().x <= pitch);
  tile.restart();
  co_await crui::sleep(at_rest);
  s.expect("And it stays there", tile.still());
  s.done();
}

crui::task<> the_grid_goes_the_way_of_the_finger(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on);
  crui::track tile{crui::widget_at(on.display, beside_it)};
  s.step("Drag to the left, without lifting");
  on.finger.press(beside_it);
  co_await crui::sleep(read_time);
  co_await glide(on, beside_it, -1, 0);
  s.expect("The tile went left", tile.moved().x < 0 && tile.one_way());
  s.step("Drag up from there");
  tile.restart();
  co_await glide(on, {beside_it.x - a_way, beside_it.y}, 0, -1);
  s.expect("The tile went up", tile.moved().y < 0 && tile.one_way());
  s.expect("And not to a side", tile.moved().x == 0);
  s.step("Drag back down and to the right");
  tile.restart();
  co_await glide(on, {beside_it.x - a_way, beside_it.y - a_way}, 1, 1);
  s.expect(
    "The tile went down and right", tile.moved().x > 0 && tile.moved().y > 0 && tile.one_way()
  );
  s.step("Rest, then lift the finger");
  co_await crui::sleep(a_rest);
  on.finger.release();
  co_await crui::sleep(at_rest);
  s.done();
}

crui::task<> a_tap_brings_a_tile_to_the_centre(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on);
  crui::track tile{crui::widget_at(on.display, beside_it)};
  const crui::area before = tile.first().where;
  s.step("Tap the tile beside the centre");
  on.finger.press(beside_it);
  co_await crui::sleep(read_time);
  on.finger.release();
  co_await crui::sleep(at_rest);
  s.expect("The tile is at the centre", middle_x(tile.last().where) == middle);
  s.expect("It came straight there", tile.one_way() && tile.moved().x == middle - middle_x(before));
  s.expect("It slid, in steps shorter than half the way", tile.longest_step().x < pitch / 2);
  s.expect("The watch still shows the applications", nav.current() == screen::applications);
  s.step("Tap the tile that stands at the left now");
  crui::track back{crui::widget_at(on.display, {middle - pitch, middle})};
  on.finger.press({middle - pitch, middle});
  co_await crui::sleep(read_time);
  on.finger.release();
  co_await crui::sleep(at_rest);
  s.expect("It is at the centre again", middle_x(back.last().where) == middle);
  s.done();
}

crui::task<> there_and_back(stage on) {
  on.finger.press(beside_it);
  co_await crui::sleep(read_time);
  co_await glide(on, beside_it, -1, 0);
  co_await glide(on, {beside_it.x - a_way, beside_it.y}, 1, 0);
  co_await crui::sleep(a_rest);
  on.finger.release();
  co_await crui::sleep(at_rest);
}

crui::task<> dragging_keeps_no_memory(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on);
  s.step("Drag the grid there and back once");
  co_await there_and_back(on);
  crui::track tile{crui::widget_at(on.display, beside_it)};
  const crui::area start = tile.first().where;
  const auto used        = on.app.heap().used;
  s.step("Drag it there and back ten times more");
  constexpr int times = 10;
  for (int i = 0; i < times; ++i) co_await there_and_back(on);
  s.expect("The tile is where it was", tile.last().where == start);
  s.measure("LVGL's heap in use", static_cast<long long>(on.app.heap().used), "bytes");
  s.expect("The watch uses no more memory than before", on.app.heap().used <= used);
  s.done();
}

constexpr entry journeys[] = {
  {"launcher_resting_finger", "A resting finger moves nothing", &a_resting_finger_moves_nothing},
  {"launcher_follows_finger", "The grid follows the finger", &the_grid_follows_the_finger},
  {"launcher_finger_way",
   "The grid goes the way of the finger",
   &the_grid_goes_the_way_of_the_finger},
  {"launcher_tap", "A tap brings a tile to the centre", &a_tap_brings_a_tile_to_the_centre},
  {"launcher_memory", "Dragging keeps no memory", &dragging_keeps_no_memory},
};

}  // namespace

std::span<const entry> launcher_finger_scenarios() { return journeys; }

}  // namespace watch::scenarios
