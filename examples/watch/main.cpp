// The watch of design/watch: a face, quick settings and a volume ring on a round display of
// 466 px, turned by a bezel.
//
//   watch    draws the screens with a knob and a finger and writes their pictures, and checks the screens
//            that have no scenario yet
//
// What the wearer meets is told in scenarios/, which watch_scenarios runs; main.cpp keeps the pictures.
//
// main.cpp starts the application and draws the watch without a window. platform/window.cpp is the
// same watch in a window, with the mouse wheel as the bezel.

#include "design/design.hpp"
#include "calendar.hpp"
#include "messages.hpp"
#include "wifi.hpp"
#include "screens/apps.hpp"
#include "screens/pages.hpp"
#include "shell.hpp"
#include "state.hpp"
#include "sample_route.hpp"
#include "town.hpp"

#include <crui/crui.hpp>
#include <crui/encoder.hpp>
#include <crui/png.hpp>
#include <crui/pointer.hpp>
#include <crui/signal.hpp>

#include <algorithm>
#include <cstdint>
#include <initializer_list>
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
  if (nav.current() != screen::home || side.get() != beside::face) return false;
  pull_up(app, finger);
  return nav.current() == screen::applications;
}

// The pictures of the face, of the quick settings that a swipe from the top edge brings, and of the
// volume that a turn of the bezel on the face shows.
int picture_the_face(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  if (!crui::write_png(screen, "watch_face.png")) return 3;
  pull_down(app, finger);
  if (!crui::write_png(screen, "watch_quick_settings.png")) return 3;
  pull_up(app, finger);
  knob.turn(crui::counter{2});
  steps(app, settled);
  knob.turn(crui::counter{-1});
  steps(app, 2);
  if (!crui::write_png(screen, "watch_volume.png")) return 3;
  swipe(app, finger, 1);
  return 0;
}

// The middles of the two buttons of the volume, from the tokens. They stand side by side around
// the middle of the face with space-6 between them. Their row is the lowest of a column that is
// centred on the face and no taller than the text area, so the point half a target below the
// middle of the face lies in it.
constexpr int to_a_button = (sig.space._6->raw() + tok.size.target->raw()) / 2;
constexpr int button_row  = across / 2 + tok.size.target->raw() / 2;
constexpr crui::point quieter{across / 2 - to_a_button, button_row};
constexpr crui::point louder{across / 2 + to_a_button, button_row};

constexpr crui::point centre{across / 2, across / 2};
// The second row of a list of messages, whose rows are as high as a target.
constexpr crui::point second_row{across / 2, across / 2 + tok.size.target->raw() / 2};
// From the middle of a target to a point space-2 inside its edge.
constexpr int near_the_edge = tok.size.target->raw() / 2 - sig.space._2->raw();

// A swipe up from the bottom edge of the face shows the launcher. A finger drags the grid, a turn of
// the bezel goes on, and a tap makes a tile the choice: the map. The second picture is taken while
// the grid is on its way.
int picture_the_launcher(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  pull_up(app, finger);
  if (!crui::write_png(screen, "watch_applications.png")) return 3;
  pull(app, finger, centre, -1, 1);
  knob.turn(crui::counter{1});
  steps(app, sliding);
  if (!crui::write_png(screen, "watch_launcher_moving.png")) return 3;
  steps(app, settled);
  knob.turn(crui::counter{-1});
  steps(app, settled);
  // The tile on the left of the centre, near the edge of its target.
  tap(app, finger, {across / 2 - pitch + near_the_edge, across / 2});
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

// A long press opens the map's menu: two rows of three keys and DARK under them, in the middle of the face.
constexpr int key_step = tok.size.target->raw() + sig.space._3->raw();
constexpr crui::point menu_key(int column, int row) {
  return {across / 2 + (column - 1) * key_step, across / 2 + (row - 1) * key_step};
}
constexpr crui::point here_key  = menu_key(0, 0);
constexpr crui::point north_key = menu_key(1, 0);
constexpr crui::point route_key = menu_key(2, 0);
constexpr crui::point dark_key  = menu_key(1, 2);
// While a route is held its own keys stand above, and the other rows half a step further down.
constexpr crui::point held_route_key{route_key.x, route_key.y + key_step / 2};
void press_in_the_menu(crui::application& app, crui::pointer<>& finger, crui::point key) {
  press_long(app, finger, centre);
  tap(app, finger, key);
}

void press_the_bezel(crui::application& app, crui::encoder<>& knob) {
  knob.press();
  steps(app, 2);
  knob.release();
  steps(app, settled);
}

constexpr int at_rest = 200;  // steps of 10 ms, past the glide and the zoom's word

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
  set_map_signal({.heard = 9, .fix = true});
  steps(app, settled);
  return crui::write_png(screen, "watch_map.png") ? 0 : 3;
}

// DARK turns the map dark, and the same key light again. The platform writes the tiles again each time.
int picture_the_dark_map(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  press_in_the_menu(app, finger, dark_key);
  draw_the_town();
  steps(app, at_rest);
  if (!crui::write_png(screen, "watch_map_dark.png")) return 3;
  press_in_the_menu(app, finger, dark_key);
  draw_the_town();
  return kept.map_dark.get() ? 38 : 0;
}

// The map's menu, the navigation that its ROUTE leads to, and the navigation's own menu with the way
// back.
int picture_the_route(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  steps(app, at_rest);
  draw_the_town();
  steps(app, settled);
  press_long(app, finger, centre);
  if (!crui::write_png(screen, "watch_map_menu.png")) return 3;
  set_the_place(shown_place);
  tap(app, finger, route_key);
  if (!take_a_route_request()) return 40;
  answer_with_the_sample();
  steps(app, settled);
  if (!crui::write_png(screen, "watch_navigation.png")) return 3;
  press_long(app, finger, centre);
  if (!crui::write_png(screen, "watch_navigation_menu.png")) return 3;
  tap(app, finger, centre);
  if (!crui::write_png(screen, "watch_map_way.png")) return 3;
  press_long(app, finger, centre);
  if (!crui::write_png(screen, "watch_map_way_menu.png")) return 3;
  steps(app, menu_closes);
  press_in_the_menu(app, finger, held_route_key);
  return 0;
}

// A press of the bezel opens the application at the centre: the map. It shows the tiles a platform
// wrote, with the place at the middle of the face, and two swipes up from the bottom edge lead back.
int open_the_navigation(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  press_the_bezel(app, knob);
  if (const int wrong = show_the_map_its_place(app, screen)) return wrong;
  if (const int wrong = picture_the_dark_map(app, finger, screen)) return wrong;
  if (const int wrong = picture_the_route(app, finger, screen)) return wrong;
  return leave_it(app, finger) ? 0 : 39;
}

// The middle of a tile of a grid of four, from the middle of the face.
constexpr int to_a_tile = (sig.space._3->raw() + tok.size.target->raw()) / 2;

// The grid of the route's choices stands below its heading, so the wide tile below it covers the
// point as far under the middle of the face.
constexpr crui::point end_route{across / 2, across / 2 + to_a_tile};

// A finger at the centre opens the map again, a long press the navigation, and a tap on the
// navigation the choices over the route. STOP ROUTE leaves for the face.
int picture_the_choices(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  tap(app, finger, centre);
  press_in_the_menu(app, finger, held_route_key);
  tap(app, finger, centre);
  if (!crui::write_png(screen, "watch_map_options.png")) return 3;
  tap(app, finger, end_route);
  pull_up(app, finger);
  return 0;
}

// One step back are the notifications the phone still has: a home screen, to the left of the
// face. A tap on the second of the three opens it, and DISMISS, where
// the quieter button of the volume stands, takes it off the list.
int picture_the_messages(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  knob.turn(crui::counter{alerts - map});
  steps(app, settled);
  tap(app, finger, centre);
  if (!crui::write_png(screen, "watch_messages.png")) return 3;
  tap(app, finger, second_row);
  if (!crui::write_png(screen, "watch_notification.png")) return 3;
  tap(app, finger, quieter);
  pull_up(app, finger);
  return 0;
}

constexpr int a_second = 100;  // steps of 10 ms
// The seconds a paused song stays on the face.
constexpr int paused_song_stays = 300;

// The desk has no card: the checks are the platform, with two invented tracks.
constexpr music_told a_song{
  "SLOW RIVER", "An Invented Band", std::chrono::seconds{104}, std::chrono::seconds{221}, false
};
constexpr music_told the_next_song{
  "SECOND SONG", "Another Invented Band", std::chrono::seconds{0}, std::chrono::seconds{180}, true
};

// The player's one button is the lowest of its column, in the middle: it plays, and pauses. A swipe to
// the left is the next track and one to the right the first again.
int play_the_music(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  using namespace std::string_view_literals;
  set_music(a_song);
  knob.turn(crui::counter{music - alerts});
  steps(app, settled);
  tap(app, finger, centre);
  if (nav.current() != screen::media) return 31;
  if (music_plays()) return 36;
  tap(app, finger, {across / 2, button_row});
  if (!crui::write_png(screen, "watch_media.png")) return 3;
  swipe(app, finger, -1);
  if (take_music_wishes().steps != 1) return 32;
  set_music(the_next_song);
  if (track_title() != "SECOND SONG"sv) return 32;
  swipe(app, finger, 1);
  if (take_music_wishes().steps != -1 || !music_plays()) return 33;
  tap(app, finger, {across / 2, button_row});
  if (music_plays()) return 34;
  const bool left = leave_it(app, finger);
  steps(app, a_second * paused_song_stays);
  return left ? 0 : 35;
}

// Three steps on is the agenda. It opens on today with the entry that runs at the centre. A step
// of the bezel is the next entry, and a finger that pulls the list up by more than an entry
// leaves it on the one after. A swipe to the left is tomorrow, where a second one changes
// nothing; two to the right are yesterday. The entry at the centre keeps its place in the day. The
// wearer may leave while the day changes.
constexpr int today = 1;

// The agenda of a watch that was told of no calendar.
crui::obj picture_with_no_calendar(crui::application& app, crui::obj screen) {
  set_calendar(calendar_is::missing);
  steps(app, settled);
  return screen;
}

int read_the_agenda(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, crui::obj screen
) {
  knob.turn(crui::counter{dates - music});
  steps(app, settled);
  tap(app, finger, centre);
  if (nav.current() != screen::agenda) return 50;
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
  if (agenda_day() != today - 1 || nav.current() != screen::agenda) return 56;
  if (!crui::write_png(screen, "watch_agenda_yesterday.png")) return 3;
  // A wearer who leaves while the day changes finds the next day when they come back.
  drag(app, finger, centre, -1, 0, sliding);
  if (!leave_it(app, finger)) return 57;
  tap(app, finger, centre);
  if (nav.current() != screen::agenda || agenda_day() != today) return 58;
  // And the day changes again: the change that ran while they were away has ended.
  swipe(app, finger, 1);
  if (agenda_day() != today - 1) return 60;
  if (!crui::write_png(picture_with_no_calendar(app, screen), "watch_agenda_none.png")) return 3;
  set_sample_calendar();
  return leave_it(app, finger) ? 0 : 59;
}

// One step of the bezel on, and a tap at the centre: the next application of the launcher opens.
bool open_the_next(
  crui::application& app, crui::encoder<>& knob, crui::pointer<>& finger, int which
) {
  knob.turn(crui::counter{1});
  steps(app, settled);
  tap(app, finger, centre);
  return heading_application() == which && nav.current() == opens[static_cast<std::size_t>(which)];
}

// The three buttons of a row stand a tile and space-3 apart, the middle one in the middle of the
// face; the row is the one the two buttons of the volume stand in.
constexpr int to_the_next = tok.size.target->raw() + sig.space._3->raw();
constexpr crui::point less{across / 2 - to_the_next, button_row};
constexpr crui::point middle{across / 2, button_row};
constexpr crui::point more{across / 2 + to_the_next, button_row};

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
  set_sample_weather();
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
  return nav.current() == screen::timer && timer_is_up() && timer_seconds() == 0;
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

// The song, the timer and the stopwatch on the face at once.
int picture_what_runs(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  set_music(a_song);
  for (const auto& [which, start] :
       {std::pair{watch::screen::stopwatch, louder},
        std::pair{watch::screen::timer, middle},
        std::pair{watch::screen::media, crui::point{across / 2, button_row}}}) {
    nav.go(which);
    steps(app, settled);
    tap(app, finger, start);
    show_the_face();
    steps(app, settled);
  }
  if (!crui::write_png(screen, "watch_face_running.png")) return 3;
  return 0;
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
  if (nav.current() != screen::alarm || !rings(true)) return 97;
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
int picture_the_way_back(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  pull_down(app, finger, sliding);
  if (!crui::write_png(screen, "watch_back.png")) return 3;
  steps(app, settled);
  return 0;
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

// A message that arrives is shown over the open screen. One that is longer than the face wraps, and a
// drag that goes on past the end of its page must not scroll anything else: no user sees which widget
// scrolled, so this looks at every one of them.
int picture_a_message(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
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
  if (!crui::write_png(screen, "watch_message.png")) return 3;
  put_message_away();
  steps(app, settled);
  receive(
    {mail_id,
     "EMAIL",
     "Zażółć gęślą jaźń i jeszcze raz",
     "Dzień dobry, spotkanie przesunięte na jutro. Czy pasuje? Pozdrawiam i do zobaczenia."},
    true
  );
  steps(app, settled);
  constexpr int toward[] = {
    -1, 1, -1, 1, 1
  };  // up past the end of the page, then down past its start
  for (const int way : toward) drag(app, finger, {across / 2, across / 2}, 0, way * 3);
  if (something_else_scrolled(screen.raw())) return 64;  // C API
  pull_up(app, finger);
  return 0;
}

// The longest name a network can have and more of a password than is shown, in the widest letters: both stay
// inside the round face, and the newest letter can be seen.
bool picture_the_longest(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  constexpr crui::point key_abc{124, 163}, key_wxyz{196, 311}, key_case{344, 237};
  constexpr std::size_t more_than_is_shown = 20;
  constexpr crui::point show{159, 385}, first_letter{180, 180};
  const wifi_told widest[] = {
    {{9}, "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", wifi_is::locked, 3, false, false}
  };
  set_wifi(widest, false);
  steps(app, settled);
  if (!crui::write_png(screen, "watch_wifi_long_row.png")) return false;
  choose_network(widest[0].id);
  steps(app, settled);
  tap(app, finger, key_case);
  tap(app, finger, key_abc);
  tap(app, finger, first_letter);
  for (std::size_t letter = 1; letter < more_than_is_shown; ++letter) {
    tap(app, finger, key_wxyz);
    tap(app, finger, first_letter);
  }
  tap(app, finger, show);
  if (nav.current() != screen::wifi_password) return false;
  if (!crui::write_png(screen, "watch_wifi_long.png")) return false;
  join_with("");
  steps(app, settled);
  if (!crui::write_png(screen, "watch_wifi_long_page.png")) return false;
  set_sample_wifi();
  pull_up(app, finger);
  return true;
}

// The Wi-Fi: the networks, the keys with a password half typed, an open group of letters, and what the watch
// says when the network refuses it. The scenarios are the checks; these are the pictures.
int picture_the_wifi(crui::application& app, crui::pointer<>& finger, crui::obj screen) {
  constexpr crui::point keys_of_pqrs{270, 220};
  constexpr crui::point first_letter{180, 163};
  nav.go(screen::wifi);
  steps(app, settled);
  if (!crui::write_png(screen, "watch_wifi.png")) return 3;
  choose_network(new_sample_network);
  steps(app, settled);
  for (int letter = 0; letter < 6; ++letter) {
    tap(app, finger, keys_of_pqrs);
    if (letter == 0 && !crui::write_png(screen, "watch_wifi_letters.png")) return 3;
    tap(app, finger, first_letter);
  }
  if (!crui::write_png(screen, "watch_wifi_password.png")) return 3;
  join_with("");
  refuse_the_sample_network();
  steps(app, settled);
  if (!crui::write_png(screen, "watch_wifi_refused.png")) return 3;
  pull_up(app, finger);
  if (!picture_the_longest(app, finger, screen)) return 3;
  pull_up(app, finger);
  return nav.current() == screen::home ? 0 : 140;
}
//! [checks]

}  // namespace watch

int main() {
  crui::application app;
  crui::display display{app, frame, crui::signal::dark};
  crui::encoder knob{display};  // before the widgets: they join its focus order as they are made
  crui::pointer finger{display};
  if (!watch::start(display.screen())) return 1;
  watch::steps(app, 5);  // past the first refresh
  if (!crui::write_png(display.screen(), "watch_face_unknown.png")) return 3;
  watch::receive_samples();
  watch::set_sample_weather();
  watch::set_sample_day();
  watch::set_sample_calendar();
  watch::set_sample_wifi();
  watch::steps(app, 5);
  if (display.screen().get<"width">() != watch::across) return 2;

  if (const int wrong = watch::picture_the_face(app, knob, finger, display.screen())) return wrong;
  if (const int wrong = watch::picture_the_launcher(app, knob, finger, display.screen()))
    return wrong;
  if (const int wrong = watch::open_the_navigation(app, knob, finger, display.screen()))
    return wrong;
  if (const int wrong = watch::picture_the_choices(app, finger, display.screen())) return wrong;
  if (const int wrong = watch::picture_the_messages(app, knob, finger, display.screen()))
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
  if (const int wrong = watch::picture_the_way_back(app, finger, display.screen())) return wrong;
  if (const int wrong = watch::pair_a_phone(app, display.screen())) return wrong;
  if (const int wrong = watch::picture_a_message(app, finger, display.screen())) return wrong;
  if (const int wrong = watch::picture_what_runs(app, finger, display.screen())) return wrong;
  return watch::picture_the_wifi(app, finger, display.screen());
}
