// crui::scenario and crui::track: a test of a program as its user meets it. A scenario is a task
// whose steps carry sentences, and a track follows a widget on the screen. The scenarios here drive
// a small panel with a finger on a clock the test moves.
#include <crui/crui.hpp>
#include <crui/png.hpp>
#include <crui/pointer.hpp>
#include <crui/scenario.hpp>

#include "check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {

using namespace crui::units;

constexpr int across = 320;
constexpr int down = 240;
constexpr int box_side = 40;

// A box that stands where `at` says, and a button that counts its clicks.
constinit crui::state<crui::length> at{100 * px};
int clicks = 0;
void clicked() { ++clicks; }

constexpr auto ui = crui::group(
  {.size = {across * px, down * px}},
  crui::button({.id = "go", .size = {100 * px, 50 * px}, .y = 150 * px, .on_clicked = &clicked}),
  crui::group({.id = "box", .size = {box_side * px, box_side * px}, .x = crui::bind(at)})
);

constinit crui::frame<across, down> frame;

static_assert(!std::is_copy_constructible_v<crui::scenario> && !std::is_move_constructible_v<crui::scenario>);
static_assert(!std::is_copy_constructible_v<crui::track<>> && !std::is_move_constructible_v<crui::track<>>);
static_assert(std::is_same_v<decltype(crui::track{std::declval<crui::obj>()}), crui::track<crui::track_places>>);

// The lines a scenario said, for the checks below.
std::vector<std::string> lines;
void keep(std::string_view line) { lines.emplace_back(line); }

// The time of one step of the test's clock, and the steps after which a scenario must have ended.
constexpr int tick_ms = 10;
constexpr crui::duration tick = tick_ms * ms;
// Past LVGL's next refresh, which comes every 33 ms.
constexpr crui::duration a_while = 4 * tick_ms * ms;
constexpr crui::duration settled = 10 * tick_ms * ms;
constexpr int most_steps = 2000;

// The reads in which the finger of a scenario moves, and the way of one read.
constexpr int reads = 8;
constexpr int a_read = 10;

crui::point middle(crui::obj widget) {
  lv_area_t where;
  lv_obj_get_coords(widget.raw(), &where);
  return {(where.x1 + where.x2) / 2, (where.y1 + where.y2) / 2};
}

// A user taps the button: the scenario says each step and each expectation in a line.
//! [tap]
crui::task<> a_tap(crui::scenario& s, crui::pointer<>& finger, crui::obj button) {
  s.step("Tap the button");
  finger.press(middle(button));
  co_await crui::sleep(tick);
  finger.release();
  co_await crui::sleep(settled);
  s.expect("The button heard one click", clicks == 1);
  s.expect("The button heard two clicks", clicks == 2);
  s.measure("clicks", clicks, "clicks");
  s.done();
}
//! [tap]

void says_its_steps_and_its_result(crui::application& app, crui::pointer<>& finger, crui::obj button) {
  lines.clear();
  clicks = 0;
  crui::scenario s{"a tap", &keep};
  check(!s.finished() && !s.succeeded());
  //! [play]
  check(crui::spawn(a_tap(s, finger, button)));
  check(crui::play(app, s, tick, most_steps));
  //! [play]
  check(s.finished() && s.passed() == 1 && s.failed() == 1 && !s.succeeded());
  const std::array<std::string_view, 6> wanted{
    "SCENARIO a tap",
    "STEP 1 Tap the button",
    "PASS The button heard one click",
    "FAIL The button heard two clicks",
    "MEASURE clicks 1 clicks",
    "RESULT a tap 1 passed 1 failed"};
  check(lines.size() == wanted.size());
  for (std::size_t i = 0; i < wanted.size() && i < lines.size(); ++i) check(lines[i] == wanted[i]);
}

// A scenario in which every expectation holds has succeeded once it is done, and not before.
void succeeds_when_all_held() {
  lines.clear();
  crui::scenario s{"all held", &keep};
  check(s.expect("One is one", true));
  check(!s.succeeded());
  s.done();
  check(s.succeeded() && s.passed() == 1 && s.failed() == 0);
}

// A scenario that never says it is done: play gives up after the steps it was given.
void play_gives_up(crui::application& app) {
  lines.clear();
  crui::scenario s{"never done", &keep};
  constexpr int given = 3;
  const auto start = lv_tick_get();
  const crui::duration began = crui::now();
  check(!crui::play(app, s, tick, given));
  check(lv_tick_get() - start == static_cast<std::uint32_t>(given) * tick.ms);
  check(crui::now().ms - began.ms == static_cast<std::uint32_t>(given) * tick.ms);
}

// A line longer than the report takes is cut, and nothing is written past it.
void cuts_a_long_line() {
  lines.clear();
  crui::scenario s{"long", &keep};
  const std::string sentence(2 * crui::longest_scenario_line, 'x');
  s.step(sentence);
  check(lines.back().size() == crui::longest_scenario_line);
  check(lines.back().starts_with("STEP 1 xxx"));
}

//! [track]
// A box that the program moves to the right in steps, as an animation would: the track has a
// sighting for each place, says how far it went, its longest step, and that it never turned round.
crui::task<> a_box_that_moves(crui::scenario& s, crui::obj box) {
  crui::track seen{box};
  s.step("Wait and watch");
  co_await crui::sleep(a_while);
  s.expect("A box that nothing moves stands still", seen.still() && seen.size() == 1);
  s.step("The box goes right");
  for (int i = 1; i <= reads; ++i) {
    at.set((100 + i * a_read) * px);
    co_await crui::sleep(a_while);
  }
  s.expect("It was seen in each place", seen.size() == reads + 1 && !seen.full());
  s.expect("It went right by the whole way", seen.moved() == crui::point{reads * a_read, 0});
  s.expect("No step was longer than one read", seen.longest_step() == crui::point{a_read, 0});
  s.expect("It never turned round", seen.one_way());
  s.expect("Its first place is where it stood", seen.first().where == crui::area{100, 0, box_side, box_side});
  s.expect("Its last place is where it stands", seen[seen.size() - 1] == seen.last() && seen.last().where.x == 100 + reads * a_read);
  s.expect("A later sighting has a later time", seen.last().at.ms > seen.first().at.ms);
  s.step("The box jumps back");
  at.set(100 * px);
  co_await crui::sleep(a_while);
  s.expect("A jump back is a turn", !seen.one_way());
  s.expect("And a long step", seen.longest_step().x == reads * a_read);
  s.expect("It is back where it started", seen.moved() == crui::point{0, 0});
  s.step("Look again from here");
  seen.restart();
  s.expect("A track that starts again has one sighting", seen.still() && seen.one_way() && seen.longest_step() == crui::point{});
  s.done();
}
//! [track]

void follows_a_widget(crui::application& app, crui::obj box) {
  lines.clear();
  at.set(100 * px);
  crui::scenario s{"a box", &keep};
  check(crui::spawn(a_box_that_moves(s, box)));
  check(crui::play(app, s, tick, most_steps));
  for (const auto& line : lines)
    if (line.starts_with("FAIL")) std::printf("%s\n", line.c_str());
  check(s.succeeded());
}

// A widget that goes up and down turns round along y, and one that is hidden is seen as hidden
// where it stands.
void sees_a_turn_along_y_and_a_hidden_widget(crui::application& app, crui::obj box) {
  crui::track seen{box};
  const auto step = [&] { app.advance(a_while), app.step(); };
  lv_obj_set_y(box.raw(), 20), step();
  lv_obj_set_y(box.raw(), 40), step();
  check(seen.one_way() && seen.moved() == crui::point{0, 40} && seen.longest_step() == crui::point{0, 20});
  lv_obj_set_y(box.raw(), 30), step();
  check(!seen.one_way() && seen.moved() == crui::point{0, 30});
  const auto before = seen.size();
  lv_obj_set_hidden(box.raw(), true), step();
  check(seen.size() == before + 1 && seen.last().hidden && !seen.first().hidden);
  check(seen.last().where == seen[before - 1].where);
  lv_obj_set_hidden(box.raw(), false), step();
  lv_obj_set_y(box.raw(), 0), step();
}

// A size that changes is a sighting, and no step: the track follows the place.
void sees_a_size(crui::application& app, crui::obj box) {
  crui::track seen{box};
  lv_obj_set_width(box.raw(), box_side + 10);
  app.advance(a_while), app.step();
  check(seen.size() == 2 && seen.last().where.width == box_side + 10 && seen.longest_step() == crui::point{});
  lv_obj_set_width(box.raw(), box_side);
  app.advance(a_while), app.step();
}

// A track with fewer places than sightings keeps the first ones, puts the newest in its last
// place and says that it is full.
void a_full_track_keeps_the_newest(crui::application& app, crui::obj box) {
  constexpr std::size_t places = 3;
  crui::track<places> seen{box};
  for (int i = 1; i <= 5; ++i) {
    lv_obj_set_y(box.raw(), i * 10);
    app.advance(a_while), app.step();
  }
  check(seen.size() == places && seen.full());
  check(seen.first().where.y == 0 && seen[1].where.y == 10 && seen.last().where.y == 50);
  seen.restart();
  check(seen.size() == 1 && !seen.full() && seen.first().where.y == 50);
  lv_obj_set_y(box.raw(), 0);
  app.advance(a_while), app.step();
}

// A track lets go of its display and its widget when it ends, and stops when the widget is
// deleted first: a refresh after either reaches nothing of the track.
void lets_go(crui::application& app, crui::display& display) {
  auto extra = crui::obj::create(display.screen());
  { crui::track first{extra}; }  // LVGL keeps the room of a widget's first handler
  const auto before = app.heap();
  {
    crui::track seen{extra};
    check(app.heap().used > before.used);  // LVGL's two handlers
  }
  check(app.heap().used == before.used);
  {
    crui::track seen{extra};
    lv_obj_set_x(extra.raw(), 10);
    app.advance(a_while), app.step();
    check(seen.size() == 2);
    lv_obj_delete(extra.raw());
    app.advance(a_while), app.step();
    check(seen.size() == 2 && seen.last().where.x == 10);  // what it saw stays
    seen.restart();
    check(seen.size() == 0 && seen.still());  // nothing left to look at
  }
  app.advance(a_while), app.step();
}

// What a press would reach: the button in its middle, the box in its own, and nothing outside
// the screen.
void finds_what_is_under_a_finger(crui::display& display, crui::obj button, crui::obj box) {
  check(crui::widget_at(display, middle(button)) == button);
  check(crui::widget_at(display, middle(box)) == box);
  const crui::obj beside = crui::widget_at(display, {across - 1, down - 1});
  check(beside && beside != button && beside != box);
  check(!crui::widget_at(display, {-5, -5}));
  // A widget of the layer above the screen is found before the one under it.
  auto above = crui::obj::create(crui::obj{lv_display_get_layer_top(display.raw())});
  lv_obj_set_size(above.raw(), across, down);
  lv_obj_set_clickable(above.raw(), true);
  lv_obj_update_layout(above.raw());
  check(crui::widget_at(display, middle(button)) == above);
  lv_obj_delete(above.raw());
  check(crui::widget_at(display, middle(button)) == button);
}

// What a user reads: the label that shows a text, only while it can be seen, and the front-most one.
void finds_a_label_by_its_text(crui::application& app, crui::display& display) {
  const auto draw = [&] { app.advance(a_while), app.step(); };  // LVGL lays out as it draws
  auto screen = display.screen();
  auto holder = crui::obj::create(screen);
  lv_obj_set_size(holder.raw(), across, down);
  auto under = crui::obj{lv_label_create(holder.raw())};
  lv_label_set_text(under.raw(), "ROUTE");
  draw();
  check(crui::widget_with_text(display, "ROUTE") == under);
  check(!crui::widget_with_text(display, "ROUT") && !crui::widget_with_text(display, "ROUTE "));
  auto over = crui::obj{lv_label_create(holder.raw())};
  lv_label_set_text(over.raw(), "ROUTE");
  draw();
  check(crui::widget_with_text(display, "ROUTE") == over);
  lv_obj_set_hidden(over.raw(), true);
  check(crui::widget_with_text(display, "ROUTE") == under);
  lv_obj_set_hidden(holder.raw(), true);
  check(!crui::widget_with_text(display, "ROUTE"));
  lv_obj_set_hidden(holder.raw(), false);
  auto above = crui::obj{lv_label_create(lv_display_get_layer_top(display.raw()))};
  lv_label_set_text(above.raw(), "ROUTE");
  draw();
  check(crui::widget_with_text(display, "ROUTE") == above);  // the layer above the screen first
  lv_obj_delete(above.raw());
  lv_obj_set_pos(under.raw(), 0, 2 * down);  // outside what it lies on
  draw();
  check(!crui::widget_with_text(display, "ROUTE"));
  lv_obj_delete(holder.raw());
}

// What must hold at every step is asked at each look, and one break is remembered to the end.
int asked = 0;
bool held = true;
bool holds_now() {
  ++asked;
  return held;
}
bool always() { return true; }

void watches_throughout() {
  lines.clear();
  asked = 0;
  crui::scenario s{"watched", &keep};
  s.throughout("The box stays whole", &holds_now);
  s.throughout("Nothing else breaks", &always);
  check(s.watching() == 2);
  s.look();
  check(asked == 1);
  held = false;
  s.look();
  held = true;
  s.look();  // it broke once: it is not asked again
  check(asked == 2);
  s.done();
  check(lines.size() == 4 && lines[1] == "FAIL The box stays whole" && lines[2] == "PASS Nothing else breaks");
  check(lines.back() == "RESULT watched 1 passed 1 failed");
  check(!s.succeeded());
}

void the_end_looks_once_more() {
  lines.clear();
  asked = 0;
  crui::scenario s{"late", &keep};
  s.throughout("It holds at the end too", &holds_now);
  held = false;
  s.done();
  held = true;
  check(asked == 1 && lines[1] == "FAIL It holds at the end too");
}

void play_looks_after_each_step(crui::application& app) {
  asked = 0;
  crui::scenario s{"stepped", &keep};
  s.throughout("It holds", &holds_now);
  const int given = 3;
  check(!crui::play(app, s, tick, given));
  check(asked == given);
  s.done();
  check(s.succeeded());
}

// A text that LVGL cannot draw whole: its own font has the characters from the space to the tilde and no Polish
// letter, no euro sign and no face.
void finds_text_that_cannot_be_drawn(crui::application& app, crui::display& display) {
  const auto draw = [&] { app.advance(a_while), app.step(); };
  auto holder = crui::obj::create(display.screen());
  auto plain = crui::obj{lv_label_create(holder.raw())};
  lv_label_set_text(plain.raw(), "ROUTE\r\n2 km ~");
  draw();
  check(!crui::undrawn_text(display));
  check(crui::undrawn_text(display).character == 0);
  auto polish = crui::obj{lv_label_create(holder.raw())};
  const auto first_undrawn = [&](const char* text) {
    lv_label_set_text(polish.raw(), text);
    const crui::undrawn found = crui::undrawn_text(display);
    check(!found || found.label == polish);
    return found.character;
  };
  check(first_undrawn("a\xc5\x82\xc3\xb3") == U'\u0142');          // the first one that is missing, not the first
  check(first_undrawn("\xe2\x82\xac 5") == U'\u20ac');               // three bytes
  check(first_undrawn("ok \xf0\x9f\x98\x80") == U'\U0001f600');      // four
  check(first_undrawn("\xc5") == 0xc5 && first_undrawn("a\x82") == 0x82);  // no UTF-8: a byte is a character
  check(first_undrawn("\xc5\xbb") == U'\u017b');
  check(static_cast<bool>(crui::undrawn_text(display)));
  lv_obj_set_hidden(polish.raw(), true);
  check(!crui::undrawn_text(display));
  lv_obj_set_hidden(polish.raw(), false);
  lv_obj_set_hidden(holder.raw(), true);
  check(!crui::undrawn_text(display));
  auto above = crui::obj{lv_label_create(lv_display_get_layer_top(display.raw()))};
  lv_label_set_text(above.raw(), "\xc3\xb3");
  lv_obj_set_hidden(holder.raw(), false);
  check(crui::undrawn_text(display).label == above);  // the layer above the screen first
  lv_obj_delete(above.raw());
  lv_obj_delete(holder.raw());
}

}  // namespace

// The screenshots a scenario asked for: the scenario's name and the picture's number.
std::vector<std::string> taken;
void shot(std::string_view name, int picture) { taken.push_back(std::string{name} + " " + std::to_string(picture)); }

// With a screenshot function a scenario shows the screen as each step left it and where an expectation did not hold, and
// says its name after its title. It takes no second picture of a screen it has shown.
void shows_the_screen_in_screenshots() {
  lines.clear();
  taken.clear();
  crui::scenario s{"with pictures", &keep, {.name = "pictured", .screenshot = &shot}};
  s.step("Look");
  check(s.expect("It is there", true));
  s.look();  // the application ran
  s.step("Touch");
  check(!s.expect("It moved", false));
  s.step("Wait");  // nothing ran since the picture of the failure: no second one of the same screen
  s.look();
  s.done();
  const std::array<std::string_view, 11> wanted{
    "SCENARIO with pictures",
    "JOURNEY pictured",
    "STEP 1 Look",
    "PASS It is there",
    "SCREEN 1 step",
    "STEP 2 Touch",
    "FAIL It moved",
    "SCREEN 2 failure",
    "STEP 3 Wait",
    "SCREEN 3 step",
    "RESULT with pictures 1 passed 1 failed"};
  check(lines.size() == wanted.size());
  for (std::size_t i = 0; i < wanted.size() && i < lines.size(); ++i) check(lines[i] == wanted[i]);
  const std::array<std::string_view, 3> shots{"pictured 1", "pictured 2", "pictured 3"};
  check(taken.size() == shots.size());
  for (std::size_t i = 0; i < shots.size() && i < taken.size(); ++i) check(taken[i] == shots[i]);
}

// A failure after the application ran gets its picture, and so does the end of the step it is in.
void a_failure_and_the_step_after_it_are_two_screens() {
  lines.clear();
  taken.clear();
  crui::scenario s{"two screens", &keep, {.name = "two", .screenshot = &shot}};
  s.step("Touch");
  s.expect("It moved", false);
  s.look();  // the application ran on
  s.done();
  check(taken.size() == 2);
  check(lines.size() == 7 && lines[4] == "SCREEN 1 failure" && lines[5] == "SCREEN 2 step");
}

// Where a scenario is awaited with no look(), as on a device, the clock says that the application ran: a
// step that follows at the same moment shows no second picture, and one that follows later does.
void the_clock_says_that_the_application_ran(crui::application& app) {
  lines.clear();
  taken.clear();
  crui::scenario s{"by the clock", &keep, {.name = "clock", .screenshot = &shot}};
  s.step("Look");
  s.step("Touch");  // shows what Look left
  check(taken.size() == 1);
  s.step("Touch again");  // the same moment: the same screen
  check(taken.size() == 1);
  app.advance(tick);
  s.step("Wait");
  check(taken.size() == 2);
  app.advance(tick);
  s.done();
  check(taken.size() == 3 && lines.back() == "RESULT by the clock 0 passed 0 failed");
}

// A name with no screenshot function is said, and nothing is shown; a scenario with no step shows nothing at its end.
void a_name_alone_takes_no_picture() {
  lines.clear();
  taken.clear();
  crui::scenario named{"named", &keep, {.name = "only_named"}};
  named.step("Look");
  named.done();
  crui::scenario still{"no step", &keep, {.name = "still", .screenshot = &shot}};
  check(still.expect("It holds", true));
  still.done();
  check(taken.empty());
  check(lines.size() == 8 && lines[1] == "JOURNEY only_named" && lines[2] == "STEP 1 Look");
  check(lines[3] == "RESULT named 0 passed 0 failed" && lines[5] == "JOURNEY still");
  check(lines[6] == "PASS It holds" && lines[7] == "RESULT no step 1 passed 0 failed");
}

// A scenario tells each look with its number, and says no line for it; one with no such hook tells nothing.
void tells_each_look() {
  lines.clear();
  taken.clear();
  crui::scenario s{"looked at", &keep, {.name = "looked", .screencast = &shot}};
  s.step("Run");
  s.look();
  s.look();
  s.done();  // looks once more itself, at what was watched throughout
  check(taken == std::vector<std::string>{"looked 1", "looked 2", "looked 3"});
  check(lines.size() == 4 && lines[3] == "RESULT looked at 0 passed 0 failed");
  taken.clear();
  crui::scenario plain{"plain", &keep, {.name = "plain"}};
  plain.look();
  check(taken.empty());
}

// A scenario that is not run here says why in place of its steps, and has neither passed nor failed.
void says_that_it_is_skipped() {
  lines.clear();
  crui::scenario s{"a flick", &keep, {.name = "flick"}};
  check(s.steps() == 0 && !s.was_skipped());
  s.skipped("a frame takes too long here");
  check(s.finished() && s.was_skipped() && s.succeeded() && s.passed() == 0 && s.failed() == 0);
  const std::array<std::string_view, 4> wanted{
    "SCENARIO a flick", "JOURNEY flick", "SKIPPED a frame takes too long here", "RESULT a flick 0 passed 0 failed"};
  check(lines.size() == wanted.size());
  for (std::size_t i = 0; i < wanted.size() && i < lines.size(); ++i) check(lines[i] == wanted[i]);
}

// A run says once what runs and where.
void says_the_run() {
  lines.clear();
  crui::say_run(&keep, "6f9b21d8+", "desk");
  check(lines.size() == 1 && lines[0] == "RUN 6f9b21d8+ desk");
}

// What LVGL's heap holds now.
std::size_t heap_in_use() {
  lv_mem_monitor_t now;
  lv_mem_monitor(&now);
  return now.total_size - now.free_size;
}

// A frame is a picture of what its display showed last. Making one takes nothing from LVGL's heap and
// draws nothing, so a scenario may take one at any moment; and it changes when the screen does.
void a_frame_is_a_picture(crui::application& app, crui::obj button) {
  constexpr int until_still = 10;  // past what the tests before left moving
  for (int i = 0; i < until_still; ++i) app.advance(settled), app.step();
  const std::size_t before = heap_in_use();
  const std::vector<std::uint8_t> first = crui::encode_png(frame);
  check(heap_in_use() == before);
  constexpr std::array<std::uint8_t, 8> signature{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
  check(first.size() > signature.size() && std::equal(signature.begin(), signature.end(), first.begin()));
  check(crui::encode_png(frame) == first);
  button.set({.hidden = true});
  check(crui::encode_png(frame) == first);  // nothing was drawn yet: the display still shows the old screen
  app.advance(settled), app.step();
  check(crui::encode_png(frame) != first);
  button.set({.hidden = false});
  app.advance(settled), app.step();
  check(crui::encode_png(frame) == first);
  const char* path = "scenario_frame_is_a_picture.png";
  check(crui::write_png(frame, path).has_value());
  std::ifstream file{path, std::ios::binary};
  const std::vector<char> read{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
  check(read.size() == first.size() && std::equal(read.begin(), read.end(), first.begin(), [](char a, std::uint8_t b) {
    return static_cast<std::uint8_t>(a) == b;
  }));
  check(!crui::write_png(frame, "no_such_directory/picture.png").has_value());
}

int main() {
  crui::application app;
  crui::display display{app, frame};
  crui::pointer finger{display};
  auto root = crui::mount<ui>(display.screen());
  check(root.has_value());
  app.step();
  const crui::obj button = root->get<"go">();
  const crui::obj box = root->get<"box">();

  says_its_steps_and_its_result(app, finger, button);
  succeeds_when_all_held();
  play_gives_up(app);
  cuts_a_long_line();
  follows_a_widget(app, box);
  sees_a_turn_along_y_and_a_hidden_widget(app, box);
  sees_a_size(app, box);
  a_full_track_keeps_the_newest(app, box);
  lets_go(app, display);
  finds_what_is_under_a_finger(display, button, box);
  finds_a_label_by_its_text(app, display);
  watches_throughout();
  the_end_looks_once_more();
  play_looks_after_each_step(app);
  finds_text_that_cannot_be_drawn(app, display);
  shows_the_screen_in_screenshots();
  a_failure_and_the_step_after_it_are_two_screens();
  the_clock_says_that_the_application_ran(app);
  a_name_alone_takes_no_picture();
  tells_each_look();
  says_that_it_is_skipped();
  says_the_run();
  a_frame_is_a_picture(app, button);
  return failures;
}
