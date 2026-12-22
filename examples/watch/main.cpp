// The watch of design/watch: a face, quick settings and a volume ring on a round display of
// 466 px, turned by a bezel.
//
//   watch    checks the three screens with a knob and a finger, the map with two, and writes watch_face.png,
//            watch_quick_settings.png and watch_volume.png
//
// main.cpp starts the application and draws the watch without a window. platform/window.cpp is the
// same watch in a window, with the mouse wheel as the bezel.

#include "design/design.hpp"
#include "messages.hpp"
#include "screens/apps.hpp"
#include "screens/pages.hpp"
#include "shell.hpp"
#include "state.hpp"
#include "tiles.hpp"

#include <crui/crui.hpp>
#include <crui/encoder.hpp>
#include <crui/png.hpp>
#include <crui/pointer.hpp>
#include <crui/signal.hpp>
#include <crui/touch.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <numbers>
#include <string_view>

namespace {

constinit crui::frame<watch::across, watch::across> frame;

}  // namespace

namespace watch {

// Moves the clock on by 10 ms and draws, `count` times.
void steps(crui::application& app, int count) {
  for (int i = 0; i < count; ++i) app.advance(10 * crui::ms), app.step();
}

// Past a slide of a page, and past the theme's transition of a button.
constexpr int settled = 40;

// Into a slide of a page: the page that comes in is built, and the one that leaves still stands.
constexpr int sliding = 5;

//! [checks]
// A tap: the finger goes down at `at`, and lifts at the next read.
void tap(crui::application& app, crui::pointer<>& finger, crui::point at) {
  finger.press(at);
  steps(app, 1);
  finger.release();
  steps(app, settled);
}

// The middle of the torch's tile, from the tokens: the four tiles stand around the middle of the
// face with space-3 between them, and the torch is the one below on the left.
constexpr int to_a_tile = (sig.space._3->raw() + tok.size.target->raw()) / 2;
constexpr crui::point torch_tile{across / 2 - to_a_tile, across / 2 + to_a_tile};

// The reads of LVGL that a swipe of the run takes, each a quarter of Signal's target on: 72 px in
// all, past the 50 px from which LVGL calls a drag a swipe.
constexpr int swipe_reads    = 6;
constexpr int reads_a_target = 4;

// A finger that moves fast takes one read of LVGL for each move; a slow one rests for a few reads
// after each, so that it has no speed when it leaves.
constexpr int fast = 1;
constexpr int slow = 5;

// A finger that goes down at `from`, moves to the side by `across_by` and down by `down_by` of a
// read at each read, and is lifted. The way of one read is always the same; `moves` is how many reads
// the finger moves, so fewer are a shorter way in a shorter time.
void drag(
  crui::application& app, crui::pointer<>& finger, crui::point from, int across_by, int down_by,
  int after = settled, int pace = fast, int moves = swipe_reads
) {
  const int read = sig.size.target->raw() / reads_a_target;
  finger.press(from);
  steps(app, 1);
  for (int i = 1; i <= moves; ++i) {
    finger.move({from.x + across_by * i * read, from.y + down_by * i * read});
    steps(app, pace);
  }
  finger.release();
  steps(app, after);
}

// A flick of the launcher's grid: fast, and four reads long, which carries the grid two tiles on.
constexpr int flick_reads = 4;
void flick(crui::application& app, crui::pointer<>& finger, crui::point from, int across_by) {
  drag(app, finger, from, across_by, 0, settled, fast, flick_reads);
}

// A finger that pulls the grid of the launcher and lets it go at rest.
void pull(
  crui::application& app, crui::pointer<>& finger, crui::point from, int across_by, int down_by
) {
  drag(app, finger, from, across_by, down_by, settled, slow);
}

// A pull of the agenda's list over two entries: as many reads as their way takes, rounded up.
constexpr int long_pull_entries = 2;
constexpr int long_pull_reads =
  (long_pull_entries * (tok.size.target->raw() + sig.space._3->raw()) * reads_a_target +
   sig.size.target->raw() - 1) /
  sig.size.target->raw();

// A finger that pulls the agenda's list two entries up or down, fast, and rests before it leaves.
void pull_far(crui::application& app, crui::pointer<>& finger, crui::point from, int down_by) {
  const int read = sig.size.target->raw() / reads_a_target;
  finger.press(from);
  steps(app, 1);
  for (int i = 1; i <= long_pull_reads; ++i) {
    finger.move({from.x, from.y + down_by * i * read});
    steps(app, fast);
  }
  steps(app, settled);
  finger.release();
  steps(app, settled);
}

// A swipe to the side, left when `way` is negative.
void swipe(crui::application& app, crui::pointer<>& finger, int way) {
  drag(app, finger, {across / 2, across / 2}, way, 0);
}

// The two edges of the face, where a swipe brings another screen.
constexpr crui::point at_the_top{across / 2, tok.layout.edge->raw() / 2};
constexpr crui::point at_the_bottom{across / 2, across - tok.layout.edge->raw() / 2};

// A swipe down that starts at the top edge, and a swipe up that starts at the bottom edge.
void pull_down(crui::application& app, crui::pointer<>& finger, int after = settled) {
  drag(app, finger, at_the_top, 0, 1, after);
}
void pull_up(crui::application& app, crui::pointer<>& finger, int after = settled) {
  drag(app, finger, at_the_bottom, 0, -1, after);
}

// Leaves an application: a swipe up from the bottom edge shows the face, and a second one the
// applications.
bool leave_it(crui::application& app, crui::pointer<>& finger) {
  pull_up(app, finger);
  if (current.get() != screen::home || side.get() != beside::face) return false;
  pull_up(app, finger);
  return current.get() == screen::applications;
}

// The row above holds three tiles: the pop-ups in the middle and the mute on the right.
constexpr crui::point popups_tile{across / 2, across / 2 - to_a_tile};
constexpr crui::point mute_tile{across / 2 + 2 * to_a_tile, across / 2 - to_a_tile};

// A swipe down from the top edge brings the quick settings over the face, and a swipe up from the
// bottom edge takes them away again. A tap switches the pop-ups off and on.
int open_the_quick_settings(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  if (!crui::write_png(screen, "watch_face.png")) return 3;
  pull_down(app, finger);
  if (current.get() != screen::quick_settings) return 4;
  tap(app, finger, popups_tile);
  if (popups_on.get()) return 5;
  tap(app, finger, popups_tile);
  if (!popups_on.get()) return 6;
  if (!crui::write_png(screen, "watch_quick_settings.png")) return 3;
  pull_up(app, finger);
  return current.get() == screen::home ? 0 : 16;
}

// The torch's tile opens the torch, lit; a swipe up from the bottom edge leaves it for the face,
// and it goes out.
int light_it_from_its_tile(crui::application& app, crui::pointer<>& finger) {
  pull_down(app, finger);
  tap(app, finger, torch_tile);
  if (current.get() != screen::torch || !torch_is_on()) return 7;
  pull_up(app, finger);
  return current.get() == screen::home && !torch_is_on() ? 0 : 15;
}

// A turn of the bezel on the face is the volume at once, and shows its ring. Two steps of the bezel make it 10 % louder, one back 5 %
// quieter, and a turn far past the end stops at the loudest.
int turn_the_volume(crui::application& app, crui::encoder<>& knob, crui::obj screen) {
  knob.turn(crui::counter{2});
  steps(app, settled);
  if (side.get() != beside::volume) return 8;
  if (volume.get().value != 50) return 9;
  knob.turn(crui::counter{-1});
  steps(app, 2);
  if (volume.get().value != 45) return 10;
  if (!crui::write_png(screen, "watch_volume.png")) return 3;
  knob.turn(crui::counter{40});
  steps(app, 2);
  return volume.get().value == loudest.value ? 0 : 11;
}

// The middles of the two buttons of the volume, from the tokens. They stand side by side around
// the middle of the face with space-6 between them. Their row is the lowest of a column that is
// centred on the face and no taller than the text area, so the point half a target below the
// middle of the face lies in it.
constexpr int to_a_button = (sig.space._6->raw() + tok.size.target->raw()) / 2;
constexpr int button_row  = across / 2 + tok.size.target->raw() / 2;
constexpr crui::point quieter{across / 2 - to_a_button, button_row};
constexpr crui::point louder{across / 2 + to_a_button, button_row};

// The volume is at its loudest. A tap on the plus leaves it there and one on the minus takes one
// step off; at silence a tap on the minus leaves it there and one on the plus adds one step.
int tap_the_volume(crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger) {
  tap(app, finger, louder);
  if (volume.get().value != loudest.value) return 17;
  tap(app, finger, quieter);
  if (volume.get().value != loudest.value - volume_step.value) return 18;
  knob.turn(crui::counter{-40});
  steps(app, 2);
  tap(app, finger, quieter);
  if (volume.get().value != 0) return 19;
  tap(app, finger, louder);
  return volume.get().value == volume_step.value ? 0 : 20;
}

// The volume lies to the right of the face and the notifications to its left: two swipes to the
// right show them, a third changes nothing, and a swipe to the left is the face again.
int go_beside(crui::application& app, crui::pointer<>& finger) {
  swipe(app, finger, 1);
  if (side.get() != beside::face) return 12;
  swipe(app, finger, 1);
  if (side.get() != beside::notifications) return 13;
  swipe(app, finger, 1);
  if (side.get() != beside::notifications) return 14;
  swipe(app, finger, -1);
  return side.get() == beside::face && current.get() == screen::home ? 0 : 47;
}

constexpr crui::point centre{across / 2, across / 2};
// From the middle of a target to a point space-2 inside its edge.
constexpr int near_the_edge = tok.size.target->raw() / 2 - sig.space._2->raw();

// A swipe up from the bottom edge of the face shows the launcher, with the stopwatch at the centre. A
// finger drags the grid: pulled down and to the left, it comes to rest with the tile above on the
// right at the centre, the music. A turn of the bezel goes on in reading order, and a finger on a
// tile makes it the choice. The picture is taken while the grid is on its way.
int turn_the_launcher(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
);

int move_the_launcher(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  pull_up(app, finger);
  if (current.get() != screen::applications || heading_application() != first_choice) return 21;
  if (!crui::write_png(screen, "watch_applications.png")) return 3;
  pull(app, finger, centre, -1, 1);
  if (heading_application() != music || current.get() != screen::applications) return 22;
  return turn_the_launcher(app, knob, finger, screen);
}

int turn_the_launcher(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  knob.turn(crui::counter{1});
  steps(app, sliding);
  if (heading_application() != dates) return 23;
  if (!crui::write_png(screen, "watch_launcher_moving.png")) return 3;
  steps(app, settled);
  knob.turn(crui::counter{-1});
  steps(app, settled);
  // The tile on the left of the centre, near the edge of its target: outside what is drawn of
  // it there, since a tile beside the centre is drawn smaller, and still the tile's to take.
  tap(app, finger, {across / 2 - pitch + near_the_edge, across / 2});
  return heading_application() == map ? 0 : 24;
}

// The top edge is no part of the grid: a finger that goes to the side there moves nothing. A pull
// to the right brings the tile on the left, and one back the map again; neither opens the choice,
// though both start on it. A flick is shorter than a pull and carries the grid further: two
// tiles, and two back.
int pull_the_launcher(crui::application& app, crui::pointer<>& finger) {
  drag(app, finger, at_the_top, -1, 0);
  if (heading_application() != map) return 42;
  pull(app, finger, centre, 1, 0);
  if (heading_application() != alerts) return 43;
  pull(app, finger, centre, -1, 0);
  if (heading_application() != map || current.get() != screen::applications) return 44;
  flick(app, finger, centre, -1);
  if (heading_application() != dates) return 45;
  flick(app, finger, centre, 1);
  return heading_application() == map && current.get() == screen::applications ? 0 : 46;
}

// An invented town for the map's picture: streets in a grid, blocks of two kinds between them, and
// water in one tile of five. What a tile shows follows from its number, so the town goes on wherever the
// map is moved.
constexpr int street_every   = 64;
constexpr int street_wide    = 6;
constexpr int block_side     = 32;
constexpr int water_every    = 5;
constexpr auto street_colour = crui::rgb(0xffffff);
constexpr auto ground_colour = crui::rgb(0xf2efe9);
constexpr auto block_colour  = crui::rgb(0xd9d0c9);
constexpr auto water_colour  = crui::rgb(0xaad3df);

auto town_at(tile which, int x, int y) {
  if (x % street_every < street_wide || y % street_every < street_wide) return street_colour;
  if ((which.x + 2 * which.y) % water_every == 0) return water_colour;
  return (x / block_side + y / block_side + which.x + which.y) % 2 == 0 ? block_colour
                                                                        : ground_colour;
}

void draw_a_tile(map_picture& picture, tile which) {
  for (int y = 0; y < tile_pixels; ++y)
    for (int x = 0; x < tile_pixels; ++x) picture.put(x, y, town_at(which, x, y));
  picture.changed();
}

// What a platform does when the map rests: it writes the tiles the view wants into their slots.
void draw_the_town() {
  const tile_view view = tiles_at(map_centre(), across);
  for (std::size_t slot = 0; slot < view.size(); ++slot) {
    draw_a_tile(map_tile(static_cast<int>(slot)), view[slot].which);
    map_holds(static_cast<int>(slot), view[slot].which);
  }
}

// The observatory of Greenwich, in millionths of a degree, and a zoom at which streets show.
constexpr std::int32_t shown_latitude  = 51'477'928;
constexpr std::int32_t shown_longitude = -1'545;
constexpr int shown_zoom               = 15;

// A finger moves the map: the centre of the view goes the other way, by as much. A move past a tile leaves
// the slots of the tiles that went out of the view empty until they are written again, and a move back
// brings the centre home. A drag on the map changes no screen.
constexpr int map_reads = 12;  // of one drag; two drags are more than a tile
int move_the_map(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  const map_point home = map_centre();
  const int read       = sig.size.target->raw() / reads_a_target;
  for (int i = 0; i < 2; ++i) drag(app, finger, centre, -1, 0, settled, slow, map_reads);
  if (current.get() != screen::map) return 130;
  if (map_centre() != map_point{home.zoom, home.x + 2 * map_reads * read, home.y}) return 131;
  if (2 * map_reads * read <= tile_pixels) return 133;
  if (!crui::write_png(screen, "watch_map_moved_empty.png")) return 3;
  draw_the_town();
  steps(app, settled);
  if (!crui::write_png(screen, "watch_map_moved.png")) return 3;
  for (int i = 0; i < 2; ++i) drag(app, finger, centre, 1, 0, settled, slow, map_reads);
  if (map_centre() != home) return 132;
  draw_the_town();
  steps(app, settled);
  return 0;
}

// A long press: the finger stays down past the time LVGL takes a press for long, 400 ms.
constexpr int held_long   = 60;
constexpr int menu_closes = 340;  // reads of 10 ms: past the three seconds the menu stays
void press_long(crui::application& app, crui::pointer<>& finger, crui::point at) {
  finger.press(at);
  steps(app, held_long);
  finger.release();
  steps(app, settled);
}

// Two taps, each a read long with a read between them.
void double_tap(crui::application& app, crui::pointer<>& finger, crui::point at) {
  for (int i = 0; i < 2; ++i) {
    finger.press(at);
    steps(app, 1);
    finger.release();
    steps(app, 1);
  }
  steps(app, settled);
}

// The bezel changes the zoom both ways, as far as the map goes, and back.
constexpr int too_many_turns = 40;
bool turn_the_zoom(crui::application& app, crui::encoder<>& knob, map_point home) {
  const auto turn = [&](int by) {
    knob.turn(crui::counter{by}), steps(app, settled);
  };
  turn(-1);
  if (map_centre() != at_zoom(home, home.zoom - 1)) return false;
  turn(-too_many_turns);
  const int farthest = map_centre().zoom;
  turn(too_many_turns);
  const int nearest = map_centre().zoom;
  turn(home.zoom - nearest);
  return farthest < home.zoom - 1 && nearest > home.zoom && map_centre() == home;
}

// A long press opens the map's menu: two rows of three keys in the middle of the face.
constexpr int key_step = tok.size.target->raw() + sig.space._3->raw();
constexpr crui::point menu_key(int column, int row) {
  return {across / 2 + (column - 1) * key_step, across / 2 + (2 * row - 1) * key_step / 2};
}
constexpr crui::point here_key  = menu_key(0, 0);
constexpr crui::point north_key = menu_key(1, 0);
constexpr crui::point route_key = menu_key(2, 0);
void press_in_the_menu(crui::application& app, crui::pointer<>& finger, crui::point key) {
  press_long(app, finger, centre);
  tap(app, finger, key);
}

// A tap leaves a moved map where it is: the menu brings it back to the place. A double tap brings the map a
// zoom nearer with the same ground at the middle of the face, wherever the map was moved to.
int tap_the_map(crui::application& app, crui::pointer<>& finger, map_point home) {
  drag(app, finger, centre, -1, 0, settled, slow, map_reads);
  if (map_centre() == home) return 134;
  const map_point moved_to = map_centre();
  tap(app, finger, centre);
  if (current.get() != screen::map || map_centre() != moved_to) return 135;
  press_in_the_menu(app, finger, here_key);
  if (map_centre() != home) return 135;
  drag(app, finger, centre, -1, 0, settled, slow, map_reads);
  const map_point away = map_centre();
  double_tap(app, finger, centre);
  if (map_centre() != at_zoom(away, away.zoom + 1)) return 136;
  press_in_the_menu(app, finger, here_key);
  return map_centre() == at_zoom(home, home.zoom + 1) ? 0 : 137;
}

// A tap beside the keys of the menu, or a while without one, closes it.
int close_the_menu(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  const auto before = crui::encode_png(screen);
  press_long(app, finger, centre);
  tap(app, finger, {across / 2, across / 8});
  if (crui::encode_png(screen) != before) return 164;
  press_long(app, finger, centre);
  steps(app, menu_closes);
  return crui::encode_png(screen) == before ? 0 : 165;
}

// A long press puts the menu on the map.
int show_the_menu(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  const auto before = crui::encode_png(screen);
  press_long(app, finger, centre);
  if (crui::encode_png(screen) == before) return 160;
  return crui::write_png(screen, "watch_map_menu.png") ? 0 : 3;
}

// Larger street names show the same ground from tiles one zoom further out. The menu's lower row chooses
// them.
int size_the_names(
  crui::application& app, crui::pointer<>& finger, crui::obj screen, map_point home
) {
  const map_point further = at_zoom(home, home.zoom - 1);
  if (const int wrong = show_the_menu(app, finger, screen)) return wrong;
  tap(app, finger, menu_key(2, 1));
  if (map_names_chosen() != map_names::twice || map_centre() != further) return 161;
  press_in_the_menu(app, finger, menu_key(1, 1));
  if (map_names_chosen() != map_names::half_again || map_centre() != further) return 162;
  press_in_the_menu(app, finger, menu_key(0, 1));
  if (map_names_chosen() != map_names::as_drawn || map_centre() != home) return 163;
  return close_the_menu(app, finger, screen);
}

int zoom_the_map(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  const map_point home = map_centre();
  if (const int wrong = tap_the_map(app, finger, home)) return wrong;
  if (!crui::write_png(screen, "watch_map_zoom.png")) return 3;
  knob.turn(crui::counter{-1});
  steps(app, settled);
  if (map_centre() != home) return 138;
  return turn_the_zoom(app, knob, home) ? 0 : 139;
}

void press_the_bezel(crui::application& app, crui::encoder<>& knob) {
  knob.press();
  steps(app, 2);
  knob.release();
  steps(app, settled);
}

// A swipe from an edge of the face is no drag of the map: the one from the top brings the quick settings,
// the one from the bottom takes them away again, and a second one leaves the map for the face. The centre
// of the map stays where it was, and the bezel opens the map again from the applications.
int leave_the_map(crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger) {
  const map_point before = map_centre();
  pull_down(app, finger);
  if (current.get() == screen::map) return 140;
  pull_up(app, finger);
  if (current.get() != screen::map) return 141;
  if (!leave_it(app, finger)) return 142;
  press_the_bezel(app, knob);
  if (current.get() != screen::map) return 143;
  return map_centre() == before ? 0 : 144;
}

// Two fingers on the map lie on a line through the middle of the face, each `half` their distance from it.
constexpr int near_together = tok.size.target->raw() / 2;
constexpr int far_apart     = 2 * near_together;   // twice as far: twice the size
constexpr int over_half  = near_together * 8 / 5;  // 0.68 of a zoom: the map glides on to the next
constexpr int under_half = near_together * 13 / 10;  // 0.38 of a zoom: the map glides back
constexpr int two_reads  = 12;                       // of one move of two fingers
constexpr int quarter    = 90;                       // degrees
constexpr int about_a_quarter =
  10;  // a way aside of less than a tenth: within 6 degrees of a quarter turn
constexpr int at_rest = 200;  // steps of 10 ms, past the glide and the zoom's word

// Where the two fingers stand when the line between them has turned by `degrees`, clockwise.
struct two_points {
  crui::point first;
  crui::point second;
};
two_points apart_by(int half, int degrees) {
  const double angle = degrees * std::numbers::pi / 180.0;
  const auto x       = static_cast<int>(std::lround(half * std::cos(angle)));
  const auto y       = static_cast<int>(std::lround(half * std::sin(angle)));
  return {
    .first  = {across / 2 - x, across / 2 - y},
    .second = {across / 2 + x, across / 2 + y},
  };
}

// Both fingers land, go from `from` to `to` apart while the line between them turns by `degrees`, and
// lift. The map then comes to rest, and the platform writes the tiles of what it shows.
void two_fingers(crui::application& app, crui::touch<>& panel, int from, int to, int degrees) {
  two_points at = apart_by(from, 0);
  panel.press(0, at.first);
  panel.press(1, at.second);
  steps(app, 1);
  for (int i = 1; i <= two_reads; ++i) {
    at = apart_by(from + (to - from) * i / two_reads, degrees * i / two_reads);
    panel.move(0, at.first);
    panel.move(1, at.second);
    steps(app, 1);
  }
  panel.release(0);
  panel.release(1);
  steps(app, at_rest);
  draw_the_town();
  steps(app, settled);
}

// The bezel by one step, and the tiles of what the map then shows.
void turn_to(crui::application& app, crui::encoder<>& knob, int step) {
  knob.turn(crui::counter{step});
  steps(app, at_rest);
  draw_the_town();
  steps(app, settled);
}

// A pinch from `from` to `to` apart rests `zooms` nearer, about the middle of the face, also when it ends
// between two zooms. It shows what the map showed before when it rests where it was, and what the bezel
// shows there otherwise. The bezel then turns the map back.
struct pinch {
  int from;
  int to;
  int zooms;
};
int pinch_the_map(
  crui::application& app, crui::encoder<>& knob, crui::touch<>& panel, crui::obj screen, pinch asked
) {
  const map_point home = map_centre();
  const auto before    = crui::encode_png(screen);
  two_fingers(app, panel, asked.from, asked.to, 0);
  if (map_centre() != at_zoom(home, home.zoom + asked.zooms)) return 150;
  const auto pinched = crui::encode_png(screen);
  if (!pinched) return 3;
  if (asked.zooms == 0) return pinched == before ? 0 : 159;
  turn_to(app, knob, -asked.zooms);
  if (map_centre() != home) return 151;
  turn_to(app, knob, asked.zooms);
  if (crui::encode_png(screen) != pinched) return 152;
  turn_to(app, knob, -asked.zooms);
  return 0;
}

// Twice and half the size, and pinches that end between two zooms.
int pinch_the_map_both_ways(
  crui::application& app, crui::encoder<>& knob, crui::touch<>& panel, crui::obj screen
) {
  constexpr pinch pinches[]{
    {.from = near_together, .to = far_apart, .zooms = 1},
    {.from = far_apart, .to = near_together, .zooms = -1},
    {.from = near_together, .to = over_half, .zooms = 1},
    {.from = near_together, .to = under_half, .zooms = 0},
  };
  for (const pinch& each : pinches)
    if (const int wrong = pinch_the_map(app, knob, panel, screen, each)) return wrong;
  return 0;
}

// Whether the map is turned by a quarter turn, clockwise: a finger that goes to the right then moves the
// middle of the face to the south and hardly to the side.
bool goes_south(crui::application& app, crui::pointer<>& finger) {
  const map_point from = map_centre();
  drag(app, finger, centre, 1, 0, settled, slow);
  const map_point to = map_centre();
  const auto south   = to.y - from.y;
  return south > near_together && std::abs(to.x - from.x) * about_a_quarter < south;
}

// The page left and built anew draws what it showed before.
int come_back_to_the_map(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen,
  const decltype(crui::encode_png(screen))& shown
) {
  if (!leave_it(app, finger)) return 155;
  press_the_bezel(app, knob);
  return current.get() == screen::map && crui::encode_png(screen) == shown ? 0 : 156;
}

// A twist of a quarter turn keeps the zoom and the middle, and the page built anew draws the same. A tap
// then turns north up again.
int twist_the_map(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::touch<>& panel,
  crui::obj screen
) {
  const map_point home = map_centre();
  const auto north     = crui::encode_png(screen);
  two_fingers(app, panel, far_apart, far_apart, quarter);
  if (map_centre() != home) return 153;
  const auto turned = crui::encode_png(screen);
  if (!turned || turned == north) return 154;
  if (const int wrong = come_back_to_the_map(app, knob, finger, screen, turned)) return wrong;
  if (!goes_south(app, finger)) return 158;
  press_in_the_menu(app, finger, here_key);
  press_in_the_menu(app, finger, north_key);
  steps(app, at_rest);
  return crui::encode_png(screen) == north ? 0 : 157;
}

int size_and_turn_the_map(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::touch<>& panel,
  crui::obj screen
) {
  steps(app, at_rest);
  draw_the_town();
  steps(app, settled);
  if (const int wrong = pinch_the_map_both_ways(app, knob, panel, screen)) return wrong;
  return twist_the_map(app, knob, finger, panel, screen);
}

int use_the_map(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::touch<>& panel,
  crui::obj screen
) {
  if (const int wrong = move_the_map(app, finger, screen)) return wrong;
  if (const int wrong = zoom_the_map(app, knob, finger, screen)) return wrong;
  if (const int wrong = size_and_turn_the_map(app, knob, finger, panel, screen)) return wrong;
  return leave_the_map(app, knob, finger);
}

// The map says that it has no place until one is told. A place told without a fix has a hollow dot, and
// the dot fills when the fix comes back.
int show_the_map_its_place(crui::application& app, crui::obj screen) {
  set_map_signal({.heard = 0, .fix = false});
  steps(app, settled);
  if (!crui::write_png(screen, "watch_map_unplaced.png")) return 3;
  set_map_home(point_of(shown_latitude, shown_longitude, shown_zoom));
  draw_the_town();
  set_map_signal({.heard = 2, .fix = false});
  steps(app, settled);
  if (!crui::write_png(screen, "watch_map_kept.png")) return 3;
  const auto kept = crui::encode_png(screen);
  set_map_signal({.heard = 9, .fix = true});
  steps(app, settled);
  if (!crui::write_png(screen, "watch_map.png")) return 3;
  return kept == crui::encode_png(screen) ? 145 : 0;
}

// The navigation, opened from the map's menu: a swipe to the side changes nothing, a long press shows the
// way back to the map and opens nothing else, and the menu's ROUTE leads there again.
int go_to_the_route_and_back(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  press_in_the_menu(app, finger, route_key);
  if (current.get() != screen::navigation) return 37;
  if (!crui::write_png(screen, "watch_navigation.png")) return 3;
  swipe(app, finger, -1);
  if (current.get() != screen::navigation) return 38;
  press_long(app, finger, centre);
  if (current.get() != screen::navigation) return 166;
  if (!crui::write_png(screen, "watch_navigation_menu.png")) return 3;
  tap(app, finger, centre);
  if (current.get() != screen::map) return 167;
  press_in_the_menu(app, finger, route_key);
  return current.get() == screen::navigation ? 0 : 168;
}

// A press of the bezel opens the application at the centre: the map. It shows the tiles a platform
// wrote, with the place at the middle of the face, its menu leads to the navigation, and two swipes up from
// the bottom edge lead back.
int open_the_navigation(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::touch<>& panel,
  crui::obj screen
) {
  press_the_bezel(app, knob);
  if (current.get() != screen::map) return 128;
  if (const int wrong = show_the_map_its_place(app, screen)) return wrong;
  if (const int wrong = use_the_map(app, knob, finger, panel, screen)) return wrong;
  if (const int wrong = size_the_names(app, finger, screen, map_centre())) return wrong;
  if (const int wrong = go_to_the_route_and_back(app, finger, screen)) return wrong;
  return leave_it(app, finger) ? 0 : 39;
}

// The grid of the route's choices stands below its heading, so its upper row reaches from above
// half a tile over the middle of the face down to just above the middle, and the wide tile below
// it covers the point as far under the middle.
constexpr crui::point tolls{across / 2 + to_a_tile, across / 2 - to_a_tile / 2};
constexpr crui::point end_route{across / 2, across / 2 + to_a_tile};

// From the launcher: a finger at the centre opens the map, and a long press on the map the navigation.
int reach_the_navigation(crui::application& app, crui::pointer<>& finger) {
  tap(app, finger, centre);
  if (current.get() != screen::map) return 129;
  press_in_the_menu(app, finger, route_key);
  return current.get() == screen::navigation ? 0 : 41;
}

// A finger at the centre opens the map again, a long press the navigation, and a tap on the
// navigation shows the choices over
// the route. Tolls are avoided at first. A tap on the tile allows them, and END ROUTE leaves for
// the face.
int choose_the_route(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  if (const int wrong = reach_the_navigation(app, finger)) return wrong;
  tap(app, finger, centre);
  if (current.get() != screen::map_options) return 25;
  if (!crui::write_png(screen, "watch_map_options.png")) return 3;
  if (!tolls_are_avoided()) return 26;
  tap(app, finger, tolls);
  if (tolls_are_avoided()) return 27;
  tap(app, finger, end_route);
  if (current.get() != screen::home) return 28;
  pull_up(app, finger);
  return current.get() == screen::applications ? 0 : 40;
}

// One step back are the notifications the phone still has: a home screen, to the left of the
// face. The second of the three stands at the middle of the face: a tap opens it. Its two answers
// stand where the two buttons of the volume do. DISMISS takes it off the list, for the platform to
// tell the phone, and goes back to the list; a swipe up from the bottom edge shows the launcher.
int answer_the_message(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  using namespace std::string_view_literals;
  knob.turn(crui::counter{alerts - map});
  steps(app, settled);
  tap(app, finger, centre);
  if (current.get() != screen::home || side.get() != beside::notifications) return 29;
  if (!crui::write_png(screen, "watch_messages.png")) return 3;
  const message_id second = messages[1].id;
  tap(app, finger, centre);
  if (current.get() != screen::notification || message_title.get() != "REVIEW"sv) return 65;
  if (!crui::write_png(screen, "watch_notification.png")) return 3;
  tap(app, finger, quieter);
  if (current.get() != screen::home || messages.size() != 2 || place_of(second)) return 30;
  const auto told = take_a_dismissal();
  if (!told || told->value != second.value || take_a_dismissal()) return 66;
  pull_up(app, finger);
  return current.get() == screen::applications ? 0 : 67;
}

// The player's one button is the lowest of its column, in the middle. A step of the bezel is the
// next track and one back the first again; a tap pauses.
int play_the_music(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  using namespace std::string_view_literals;
  knob.turn(crui::counter{music - alerts});
  steps(app, settled);
  tap(app, finger, centre);
  if (current.get() != screen::media) return 31;
  if (!crui::write_png(screen, "watch_media.png")) return 3;
  knob.turn(crui::counter{1});
  steps(app, 2);
  if (track_title() != "PAPER BOATS"sv) return 32;
  knob.turn(crui::counter{-1});
  steps(app, 2);
  if (track_title() != "NIGHT DRIVE"sv || !music_plays()) return 33;
  tap(app, finger, {across / 2, button_row});
  if (music_plays()) return 34;
  return leave_it(app, finger) ? 0 : 35;
}

// Three steps on is the agenda. It opens on today with the entry that runs at the centre. A step
// of the bezel is the next entry, and a finger that pulls the list up by more than an entry
// leaves it on the one after. A swipe to the left is tomorrow, where a second one changes
// nothing; two to the right are yesterday. The entry at the centre keeps its place in the day. The
// wearer may leave while the day changes.
constexpr int today = 1;
int read_the_agenda(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  knob.turn(crui::counter{dates - music});
  steps(app, settled);
  tap(app, finger, centre);
  if (current.get() != screen::agenda) return 50;
  if (agenda_day() != today || agenda_entry() != 1) return 51;
  if (!crui::write_png(screen, "watch_agenda.png")) return 3;
  knob.turn(crui::counter{1});
  steps(app, settled);
  if (agenda_entry() != 2) return 52;
  pull(app, finger, centre, 0, -1);
  if (agenda_entry() != 3 || agenda_day() != today) return 53;
  // A long, fast pull follows the finger to its end, two entries on: the page takes swipes to the
  // side, and a pull that is dragged is none. The finger rests before it leaves, so nothing
  // carries the list further, and the same pull back ends where it began.
  pull_far(app, finger, centre, -1);
  if (agenda_entry() != 3 + long_pull_entries) return 61;
  pull_far(app, finger, centre, 1);
  if (agenda_entry() != 3) return 62;
  swipe(app, finger, -1);
  if (agenda_day() != today + 1 || agenda_entry() != 3) return 54;
  swipe(app, finger, -1);
  if (agenda_day() != today + 1) return 55;
  swipe(app, finger, 1);
  swipe(app, finger, 1);
  if (agenda_day() != today - 1 || current.get() != screen::agenda) return 56;
  if (!crui::write_png(screen, "watch_agenda_yesterday.png")) return 3;
  // A wearer who leaves while the day changes finds the next day when they come back.
  drag(app, finger, centre, -1, 0, sliding);
  if (!leave_it(app, finger)) return 57;
  tap(app, finger, centre);
  if (current.get() != screen::agenda || agenda_day() != today) return 58;
  // And the day changes again: the change that ran while they were away has ended.
  swipe(app, finger, 1);
  if (agenda_day() != today - 1) return 60;
  return leave_it(app, finger) ? 0 : 59;
}

// One step of the bezel on, and a tap at the centre: the next application of the launcher opens.
bool open_the_next(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, int which
) {
  knob.turn(crui::counter{1});
  steps(app, settled);
  tap(app, finger, centre);
  return heading_application() == which && current.get() == opens[static_cast<std::size_t>(which)];
}

// The three buttons of a row stand a tile and space-3 apart, the middle one in the middle of the
// face; the row is the one the two buttons of the volume stand in.
constexpr int to_the_next = tok.size.target->raw() + sig.space._3->raw();
constexpr crui::point less{across / 2 - to_the_next, button_row};
constexpr crui::point middle{across / 2, button_row};
constexpr crui::point more{across / 2 + to_the_next, button_row};

constexpr int a_second = 100;  // steps of 10 ms

// Each group of sky codes has its word: one code of each is asked.
bool names_the_skies() {
  struct asked {
    int code;
    std::string_view word;
  };
  constexpr asked all[]{
    {0, "CLEAR"},
    {2, "CLOUDY"},
    {3, "OVERCAST"},
    {48, "FOG"},
    {63, "RAIN"},
    {75, "SNOW"},
    {81, "SHOWERS"},
    {86, "SNOW"},
    {99, "STORM"},
  };
  return std::ranges::all_of(all, [](const asked& a) { return sky_of(a.code) == a.word; });
}

// The page shows what a platform fetched, and who it is from.
int see_the_weather(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  if (!open_the_next(app, knob, finger, sky)) return 80;
  if (!crui::write_png(screen, "watch_weather.png")) return 3;
  if (!names_the_skies()) return 127;
  set_weather({.sky_code = 61, .now = -3, .highest = 2, .lowest = -7, .from = "INVENTED"});
  steps(app, settled);
  if (!crui::write_png(screen, "watch_weather_told.png")) return 3;
  set_weather({.sky_code = 2, .now = 12, .highest = 14, .lowest = 6, .from = ""});
  return leave_it(app, finger) ? 0 : 81;
}

// The timer starts at five minutes. Four steps of the bezel back make it one, and a tap on the
// minus changes nothing more. It runs on while the launcher is open, and its screen comes to the
// front when the minute is over. A tap winds it up again.
int run_the_timer(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  if (!open_the_next(app, knob, finger, timer)) return 82;
  if (!crui::write_png(screen, "watch_timer.png")) return 3;
  knob.turn(crui::counter{-4});
  steps(app, 2);
  tap(app, finger, less);
  if (timer_seconds() != 60) return 83;
  tap(app, finger, middle);
  return leave_it(app, finger) ? 0 : 84;
}

// Half a minute on, the timer has half of it left, give or take the two taps.
bool half_is_left() { return timer_seconds() <= 30 && timer_seconds() >= 28 && !timer_is_up(); }
bool time_is_up() {
  return current.get() == screen::timer && timer_is_up() && timer_seconds() == 0;
}

int let_the_timer_run(crui::application& app, crui::pointer<>& finger) {
  steps(app, 30 * a_second);
  if (!half_is_left()) return 85;
  steps(app, 31 * a_second);
  if (!time_is_up()) return 86;
  tap(app, finger, middle);
  if (timer_is_up() || timer_seconds() != 60) return 87;
  return leave_it(app, finger) ? 0 : 88;
}

constexpr bool ran_a_minute(int tenths) { return tenths >= 612 && tenths <= 616; }

// The stopwatch runs from a tap to a tap, past the end of a minute, and stands after the second
// tap. The other square sets it back.
int run_the_stopwatch(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  if (!open_the_next(app, knob, finger, stopwatch)) return 89;
  tap(app, finger, louder);
  steps(app, 61 * a_second);
  tap(app, finger, louder);
  const int ran = stopwatch_tenths();
  // Two taps of 41 steps each, and 61 seconds between them: 614 tenths, give or take a frame.
  if (stopwatch_runs() || !ran_a_minute(ran)) return 90;
  steps(app, a_second);
  if (stopwatch_tenths() != ran) return 91;
  if (!crui::write_png(screen, "watch_stopwatch.png")) return 3;
  tap(app, finger, quieter);
  if (stopwatch_tenths() != 0) return 92;
  return leave_it(app, finger) ? 0 : 93;
}

// The middle of the alarm's time, which a tap makes change its minutes: the column of the screen
// is a label, the time, the row of buttons and a caption, and the time stands a target above the
// middle of the row.
constexpr crui::point alarm_time{across / 2, button_row - to_the_next};

// The alarm stands at seven. A tap on the plus is an hour more; a tap on the time, and the minus
// takes five minutes off. The switch sets it. When the clock shows its time, its screen comes to
// the front, and the switch ends the ringing and leaves the alarm set.
int set_the_alarm(crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger) {
  if (!open_the_next(app, knob, finger, alarm)) return 94;
  tap(app, finger, more);
  tap(app, finger, alarm_time);
  tap(app, finger, less);
  tap(app, finger, middle);
  if (alarm_minutes() != 7 * 60 + 55 || !alarm_is_set() || alarm_rings()) return 95;
  return leave_it(app, finger) ? 0 : 96;
}

// Whether the alarm rings, on its screen and for the platform's speaker alike.
bool rings(bool wanted) { return alarm_rings() == wanted && rings_now() == wanted; }

int hear_the_alarm(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  clock = "07:55";
  steps(app, settled);
  if (current.get() != screen::alarm || !rings(true)) return 97;
  if (!crui::write_png(screen, "watch_alarm.png")) return 3;
  tap(app, finger, middle);
  clock = "10:09";
  if (!rings(false) || !alarm_is_set()) return 98;
  return leave_it(app, finger) ? 0 : 99;
}

// Opening the torch lights it, a tap switches it off, and leaving it leaves it off.
int light_the_torch(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  if (!open_the_next(app, knob, finger, torch) || !torch_is_on()) return 100;
  if (!crui::write_png(screen, "watch_torch.png")) return 3;
  tap(app, finger, centre);
  if (torch_is_on()) return 101;
  tap(app, finger, centre);
  return leave_it(app, finger) && !torch_is_on() ? 0 : 102;
}

// A breath is four seconds in and four out: after nine seconds one is taken.
int breathe(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  if (!open_the_next(app, knob, finger, breath)) return 103;
  steps(app, 2 * a_second);
  if (!crui::write_png(screen, "watch_breath.png")) return 3;
  steps(app, 7 * a_second);
  if (breaths_taken() != 1) return 104;
  return leave_it(app, finger) ? 0 : 105;
}

int count_the_water(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  if (!open_the_next(app, knob, finger, water)) return 106;
  knob.turn(crui::counter{3});
  steps(app, 2);
  tap(app, finger, louder);
  if (glasses_drunk() != 4) return 107;
  if (!crui::write_png(screen, "watch_water.png")) return 3;
  tap(app, finger, quieter);
  knob.turn(crui::counter{-9});
  steps(app, 2);
  if (glasses_drunk() != 0) return 108;
  return leave_it(app, finger) ? 0 : 109;
}

// A tap on ROLL tumbles the die and leaves it on one of its six faces.
int roll_the_dice(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  if (!open_the_next(app, knob, finger, dice)) return 110;
  tap(app, finger, middle);
  steps(app, settled);
  if (dice_face() < 1 || dice_face() > 6) return 111;
  if (!crui::write_png(screen, "watch_dice.png")) return 3;
  return leave_it(app, finger) ? 0 : 112;
}

// A key of the calculator, by its column and row: four of each, around a point a little below
// the middle of the face.
constexpr crui::point key_at(int column, int row) {
  const int a_key = tok.size.key->raw() + sig.space._1->raw();
  const int first = -3 * a_key / 2;
  return {
    across / 2 + first + column * a_key,
    across / 2 + tok.layout.keys_down->raw() + first + row * a_key
  };
}

// Taps the keys, and says whether the calculator then shows the result.
bool gives(
  crui::application& app, crui::pointer<>& finger, std::initializer_list<crui::point> keys,
  std::string_view result
) {
  for (const crui::point key : keys) tap(app, finger, key);
  return sums_result() == result;
}

// 12 x 3 = 36, divided by nothing is no number until C, and 7 - 9 = -2.
int work_out_sums(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  if (!open_the_next(app, knob, finger, sums)) return 113;
  if (!gives(
        app, finger, {key_at(0, 2), key_at(1, 2), key_at(3, 1), key_at(2, 2), key_at(2, 3)}, "36"
      ))
    return 114;
  if (!crui::write_png(screen, "watch_sums.png")) return 3;
  if (!gives(app, finger, {key_at(3, 0), key_at(1, 3), key_at(2, 3)}, "---")) return 115;
  if (!gives(
        app, finger, {key_at(0, 3), key_at(0, 0), key_at(3, 2), key_at(2, 0), key_at(2, 3)}, "-2"
      ))
    return 116;
  return leave_it(app, finger) ? 0 : 117;
}

// About the watch holds the one way to forget the paired phone: the first tap asks, the second
// does it, once: more taps do nothing.
int read_about(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  if (!open_the_next(app, knob, finger, about)) return 118;
  if (!crui::write_png(screen, "watch_about.png")) return 3;
  tap(app, finger, middle);
  if (take_a_forgetting()) return 120;
  tap(app, finger, middle);
  if (!take_a_forgetting() || take_a_forgetting()) return 121;
  tap(app, finger, middle);
  tap(app, finger, middle);
  if (take_a_forgetting()) return 122;
  return leave_it(app, finger) ? 0 : 119;
}

// A swipe down that starts at the top edge sends the applications back down, and the face they
// were opened from comes from above: the picture is taken while both are on the face.
int leave_the_launcher(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  pull_down(app, finger, sliding);
  if (current.get() != screen::home) return 36;
  if (!crui::write_png(screen, "watch_back.png")) return 3;
  steps(app, settled);
  return side.get() == beside::face ? 0 : 48;
}

// A phone that pairs shows its code over the open page, and the page is back when it is done.
int pair_a_phone(crui::application& app, crui::obj screen) {
  pairing_code = "123456";
  steps(app, settled);
  if (!crui::write_png(screen, "watch_pairing.png")) return 3;
  pairing_code = "";
  return 0;
}

// A message that arrives is shown over the open screen, and putting it away goes back there. One that is longer
// than the face wraps.
// Whether a widget below `o` is scrolled that is not the message's own page: a drag that goes on past the
// end of that page must not move the screen or a holder of pages.
bool something_else_scrolled(lv_obj_t* o) {                                       // C API
  const bool own   = lv_obj_get_scroll_dir(o) == LV_DIR_VER;                      // C API
  const bool moved = lv_obj_get_scroll_x(o) != 0 || lv_obj_get_scroll_y(o) != 0;  // C API
  if (moved && !own) return true;
  const auto count = static_cast<int32_t>(lv_obj_get_child_count(o));  // C API
  for (int32_t i = 0; i < count; ++i)
    if (something_else_scrolled(lv_obj_get_child(o, i))) return true;  // C API
  return false;
}

// A swipe to the volume and a swipe back, the second while the pages of the first still
// slide, a little later each time: every swipe is taken, and the face is drawn as it was before.
int swipe_there_and_back(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  constexpr int waits[] = {settled, 25, 20, 15, 10, sliding};
  show_the_face();
  steps(app, settled);
  const auto before = crui::encode_png(screen);
  if (!before) return 3;
  for (const int wait : waits) {
    drag(app, finger, {across / 2, across / 2}, -1, 0, wait);
    if (side.get() != beside::volume) return 70;
    drag(app, finger, {across / 2, across / 2}, 1, 0, settled);
    if (side.get() != beside::face) return 71;
    const auto after = crui::encode_png(screen);
    if (!after || *after != *before) return 72;
  }
  return 0;
}

int receive_a_message(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  constexpr message_id mail_id{40};
  show_the_face();
  steps(app, settled);
  receive(
    {mail_id,
     "EMAIL",
     "Zażółć gęślą jaźń i jeszcze raz",
     "Dzień dobry, spotkanie przesunięte na jutro na 9:30. Czy pasuje? Pozdrawiam..."},
    true
  );
  steps(app, settled);
  if (current.get() != screen::notification || messages[0].id.value != mail_id.value) return 61;
  if (!crui::write_png(screen, "watch_message.png")) return 3;
  put_message_away();
  steps(app, settled);
  if (current.get() != screen::home) return 62;
  // The phone writes the message anew: it is shown again, and stays one row of the list.
  const std::size_t rows = messages.size();
  receive(
    {mail_id,
     "EMAIL",
     "Zażółć gęślą jaźń i jeszcze raz",
     "Dzień dobry, spotkanie przesunięte na jutro. Czy pasuje? Pozdrawiam i do zobaczenia."},
    true
  );
  steps(app, settled);
  if (messages.size() != rows) return 68;
  constexpr int toward[] = {
    -1, 1, -1, 1, 1
  };  // up past the end of the page, then down past its start
  for (const int way : toward) drag(app, finger, {across / 2, across / 2}, 0, way * 3);
  if (something_else_scrolled(screen.raw())) return 64;  // C API
  pull_up(app, finger);
  return current.get() == screen::home ? 0 : 63;
}

// A message the phone clears while it is open leaves the screen and the list. The list keeps the
// newest eight: a ninth pushes the oldest out, and one that only joins the list covers nothing.
int keep_the_messages(crui::application& app) {
  const message_id open = messages[0].id;
  open_message(open);
  steps(app, settled);
  if (current.get() != screen::notification) return 73;
  clear_message(open);
  steps(app, settled);
  if (current.get() != screen::home || place_of(open)) return 74;
  const message_id oldest = messages[messages.size() - 1].id;
  for (std::uint32_t id = 100; messages.size() < most_messages; ++id)
    receive({message_id{id}, "NEWS", "ONE MORE", ""}, false);
  if (!place_of(oldest) || current.get() != screen::home) return 75;
  receive({message_id{99}, "NEWS", "THE NINTH", ""}, false);
  return messages.size() == most_messages && !place_of(oldest) ? 0 : 76;
}

// A notification that is shown at once asks for one chime. The mute's tile keeps the speaker
// silent: no chime, and no ring while the timer is up.
int mute_the_watch(crui::application& app, crui::pointer<>& finger) {
  show_the_face();
  receive({message_id{200}, "NEWS", "A CHIME", ""}, true);
  if (!take_a_chime() || take_a_chime()) return 123;
  put_message_away();
  steps(app, settled);
  pull_down(app, finger);
  tap(app, finger, mute_tile);
  if (!muted.get()) return 124;
  receive({message_id{201}, "NEWS", "NO CHIME", ""}, true);
  if (take_a_chime()) return 125;
  put_message_away();
  steps(app, settled);
  muted = false;
  return rings_now() ? 126 : 0;
}
//! [checks]

}  // namespace watch

int main() {
  crui::application app;
  crui::display display{app, frame, crui::signal::dark};
  crui::encoder knob{display};  // before the widgets: they join its focus order as they are made
  crui::pointer finger{display};
  crui::touch panel{display};  // a second pointer, which knows two fingers
  if (!watch::start(display.screen())) return 1;
  watch::receive_samples();
  watch::steps(app, 5);  // past the first refresh
  if (display.screen().get<"width">() != watch::across) return 2;

  if (const int wrong = watch::open_the_quick_settings(app, finger, display.screen())) return wrong;
  if (const int wrong = watch::light_it_from_its_tile(app, finger)) return wrong;
  if (const int wrong = watch::turn_the_volume(app, knob, display.screen())) return wrong;
  if (const int wrong = watch::tap_the_volume(app, knob, finger)) return wrong;
  if (const int wrong = watch::go_beside(app, finger)) return wrong;
  if (const int wrong = watch::move_the_launcher(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::pull_the_launcher(app, finger)) return wrong;
  if (const int wrong = watch::open_the_navigation(app, knob, finger, panel, display.screen()))
    return wrong;
  if (const int wrong = watch::choose_the_route(app, finger, display.screen())) return wrong;
  if (const int wrong = watch::answer_the_message(app, knob, finger, display.screen()))
    return wrong;
  if (const int wrong = watch::play_the_music(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::read_the_agenda(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::see_the_weather(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::run_the_timer(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::let_the_timer_run(app, finger)) return wrong;
  if (const int wrong = watch::run_the_stopwatch(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::set_the_alarm(app, knob, finger)) return wrong;
  if (const int wrong = watch::hear_the_alarm(app, finger, display.screen())) return wrong;
  if (const int wrong = watch::light_the_torch(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::breathe(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::count_the_water(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::roll_the_dice(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::work_out_sums(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::read_about(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::leave_the_launcher(app, finger, display.screen())) return wrong;
  if (const int wrong = watch::pair_a_phone(app, display.screen())) return wrong;
  if (const int wrong = watch::swipe_there_and_back(app, finger, display.screen())) return wrong;
  if (const int wrong = watch::receive_a_message(app, finger, display.screen())) return wrong;
  if (const int wrong = watch::keep_the_messages(app)) return wrong;
  return watch::mute_the_watch(app, finger);
}
