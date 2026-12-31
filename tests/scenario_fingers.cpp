// editor-check: skip, the test names where a stroke puts the finger, an internal that the stubs do not declare
// The finger of a scenario: where a widget lies and its middle, the state a widget is in, and a tap, a long
// press and a stroke as tasks. A stroke is checked with a finger that writes down each of its moves and the
// time of it, on a clock stepped as a host steps it and as a device with a longer frame does.
#include <crui/crui.hpp>
#include <crui/gesture.hpp>
#include <crui/pointer.hpp>
#include <crui/scenario.hpp>

#include "check.hpp"

#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace crui::units;

constexpr int across = 320;
constexpr int down = 240;
constexpr int swipe_room = 120;
constexpr int button_x = 20, button_y = 150, button_width = 100, button_height = 50;

int clicks = 0;
int swipes = 0;
void clicked() { ++clicks; }
void swiped(crui::swipe) { ++swipes; }

// A button, and above it a box that hears swipes: a box takes presses, as a plain group does not.
constexpr auto ui = crui::group(
  {.size = {across * px, down * px}},
  crui::box({.scroll_dir = "none", .size = {across * px, swipe_room * px}, .on_swiped = &swiped}),
  crui::button({
    .id = "go",
    .size = {button_width * px, button_height * px},
    .x = button_x * px,
    .y = button_y * px,
    .on_clicked = &clicked,
  })
);

constinit crui::frame<across, down> frame;

// The step of a host's clock, and of a device that takes three reads of a finger for a frame.
constexpr crui::duration a_host_step = crui::finger_read;
constexpr crui::duration a_device_frame{3 * crui::finger_read.ms};
// Past the pointer's long press of 400 ms.
constexpr crui::duration held_long = 600 * ms;
constexpr crui::duration held_short = 100 * ms;
constexpr int most_steps = 400;
// Past LVGL's next read of the pointer and its refresh, which come every 33 ms.
constexpr crui::duration settled = 100 * ms;

static_assert(crui::scenario_finger<crui::pointer<>>);
static_assert(!crui::scenario_finger<crui::display>);
static_assert(crui::middle(crui::area{10, 20, 100, 50}) == crui::point{60, 45});
static_assert(crui::middle(crui::area{0, 0, 1, 1}) == crui::point{0, 0});

// The way of a stroke: a sixth of it for each read.
constexpr crui::finger_stroke sideways{.from = {200, 100}, .to = {80, 40}, .takes = 6 * crui::finger_read.ms * ms};
static_assert(crui::detail::on_the_way(sideways, {}) == sideways.from);
static_assert(crui::detail::on_the_way(sideways, crui::finger_read) == crui::point{180, 90});
static_assert(crui::detail::on_the_way(sideways, {3 * crui::finger_read.ms}) == crui::point{140, 70});
static_assert(crui::detail::on_the_way(sideways, sideways.takes) == sideways.to);
static_assert(crui::detail::on_the_way(sideways, {sideways.takes.ms + 1}) == sideways.to, "it never goes past its end");
static_assert(crui::detail::on_the_way({.from = {5, 5}, .to = {9, 9}, .takes = {}}, {}) == crui::point{9, 9});

// A finger that writes down what it was told, and when.
struct written_finger {
  struct move {
    crui::point at;
    std::uint32_t when;
  };
  std::vector<move> moves;
  std::uint32_t pressed = 0;
  std::uint32_t released = 0;
  crui::point pressed_at{};
  int presses = 0;
  int releases = 0;

  void press(crui::point at) { pressed_at = at, pressed = crui::now().ms, ++presses; }
  void move(crui::point at) { moves.push_back({at, crui::now().ms}); }
  void release() { released = crui::now().ms, ++releases; }
};
static_assert(crui::scenario_finger<written_finger>);

template <class Task>
void run(crui::application& app, Task&& task, crui::duration step) {
  bool ended = false;
  const auto all = [](Task one, bool& done) -> crui::task<> {
    co_await std::move(one);
    done = true;
  };
  check(crui::spawn(all(std::forward<Task>(task), ended)));
  for (int i = 0; i < most_steps && !ended; ++i) app.advance(step), app.step();
  check(ended);
}

void a_widget_says_where_it_lies(crui::obj button) {
  check(crui::area_of(button) == crui::area{button_x, button_y, button_width, button_height});
  check(crui::middle(button) == crui::point{button_x + button_width / 2, button_y + button_height / 2});
}

void a_widget_says_its_state(crui::obj button) {
  check(!crui::has_state<"checked">(button) && !crui::has_state<"disabled">(button));
  lv_obj_add_state(button.raw(), LV_STATE_DISABLED);
  check(crui::has_state<"disabled">(button) && !crui::has_state<"checked">(button));
  lv_obj_remove_state(button.raw(), LV_STATE_DISABLED);
  lv_obj_add_state(button.raw(), LV_STATE_CHECKED);
  check(crui::has_state<"checked">(button) && !crui::has_state<"disabled">(button));
  lv_obj_remove_state(button.raw(), LV_STATE_CHECKED);
  check(!crui::has_state<"checked">(button));
}

void a_tap_is_one_click(crui::application& app, crui::pointer<>& finger, crui::obj button) {
  for (const crui::duration step : {a_host_step, a_device_frame}) {
    clicks = 0;
    run(app, crui::tap(finger, crui::middle(button)), step);
    for (int i = 0; i < 5; ++i) app.advance(step), app.step();
    check(clicks == 1);
  }
}

int long_presses = 0;
void pressed_long(lv_event_t*) { ++long_presses; }

void a_press_is_long_when_it_is_held_long(crui::application& app, crui::pointer<>& finger, crui::obj button) {
  lv_obj_add_event_cb(button.raw(), &pressed_long, LV_EVENT_LONG_PRESSED, nullptr);
  run(app, crui::press_and_hold(finger, crui::middle(button), held_short), a_host_step);
  check(long_presses == 0);
  run(app, crui::press_and_hold(finger, crui::middle(button), held_long), a_host_step);
  check(long_presses == 1);
  written_finger written;
  run(app, crui::press_and_hold(written, {7, 9}, held_long), a_host_step);
  check(written.presses == 1 && written.releases == 1 && written.moves.empty());
  check(written.pressed_at == crui::point{7, 9} && written.released - written.pressed == held_long.ms);
}

// The finger is where the clock puts it: the same way in the same time, whatever the step of the clock.
void a_stroke_follows_the_clock(crui::application& app) {
  written_finger fine;
  run(app, crui::drag(fine, sideways), a_host_step);
  check(fine.presses == 1 && fine.releases == 1 && fine.pressed_at == sideways.from);
  check(fine.moves.size() == 6);
  if (fine.moves.size() == 6) {
    check(fine.moves[0].at == crui::point{180, 90} && fine.moves[2].at == crui::point{140, 70});
    check(fine.moves[5].at == sideways.to);
    check(fine.moves[0].when - fine.pressed == crui::finger_read.ms);
    check(fine.moves[5].when - fine.pressed == sideways.takes.ms);
    check(fine.released - fine.moves[5].when == crui::finger_read.ms);
  }

  written_finger coarse;
  run(app, crui::drag(coarse, sideways), a_device_frame);
  check(coarse.presses == 1 && coarse.releases == 1);
  check(coarse.moves.size() == 2);  // a frame of three reads is one move for three
  if (coarse.moves.size() == 2) {
    check(coarse.moves[0].at == crui::point{140, 70});
    check(coarse.moves[1].at == sideways.to);
    check(coarse.moves[1].when - coarse.pressed == sideways.takes.ms);
    check(coarse.released > coarse.moves[1].when);
  }
}

// A stroke of no time is one move to its end.
void a_stroke_of_no_time_still_arrives(crui::application& app) {
  written_finger at_once;
  run(app, crui::drag(at_once, {.from = {5, 5}, .to = {9, 9}, .takes = {}}), a_host_step);
  check(at_once.moves.size() == 1 && at_once.presses == 1 && at_once.releases == 1);
  if (!at_once.moves.empty()) check(at_once.moves[0].at == crui::point{9, 9});
}

void a_finger_that_rests_leaves_later(crui::application& app) {
  written_finger rested;
  run(app, crui::drag(rested, {.from = sideways.from, .to = sideways.to, .takes = sideways.takes, .rests = held_short}), a_host_step);
  check(!rested.moves.empty());
  if (!rested.moves.empty()) {
    check(rested.moves.back().at == sideways.to);
    check(rested.released - rested.moves.back().when == crui::finger_read.ms + held_short.ms);
  }
}

// LVGL's own pointer went the whole way: it stands at the end of the stroke, at a host's step and at a device's.
void a_pointer_arrives(crui::application& app, crui::pointer<>& finger) {
  for (const crui::duration step : {a_host_step, a_device_frame}) {
    run(app, crui::drag(finger, {.from = {300, 20}, .to = {40, 100}, .takes = sideways.takes}), step);
    for (int i = 0; i < 3; ++i) app.advance(step), app.step();
    lv_point_t stands{};
    lv_indev_get_point(finger.raw(), &stands);
    check(stands.x == 40 && stands.y == 100);
  }
}

// A swipe over the box, then a long press of the button.
constexpr crui::finger_stroke a_swipe{.from = {250, 60}, .to = {130, 60}, .takes = 6 * crui::finger_read.ms * ms};

//! [fingers]
crui::task<> a_swipe_and_a_long_press(crui::scenario& s, crui::pointer<>& finger, crui::obj button) {
  s.step("Swipe to the left");
  co_await crui::drag(finger, a_swipe);
  co_await crui::sleep(settled);
  s.expect("The box heard one swipe", swipes == 1);
  s.step("Press the button for a long time");
  co_await crui::press_and_hold(finger, crui::middle(button), held_long);
  co_await crui::sleep(settled);
  s.expect("It heard a long press", long_presses == 1);
  s.expect("It is not left pressed", !crui::has_state<"pressed">(button));
  s.done();
}
//! [fingers]

void quiet(std::string_view) {}

// The same scenario holds at a host's step and at the frame of a device.
void a_scenario_moves_the_finger(crui::application& app, crui::pointer<>& finger, crui::obj button) {
  for (const crui::duration step : {a_host_step, a_device_frame}) {
    swipes = 0;
    clicks = 0;
    long_presses = 0;
    crui::scenario s{"a swipe and a long press", &quiet};
    check(crui::spawn(a_swipe_and_a_long_press(s, finger, button)));
    check(crui::play(app, s, step, most_steps));
    check(s.succeeded() && s.passed() == 3);
    check(clicks == 1);  // the swipe clicked nothing; LVGL clicks a widget when a long press on it ends, too
  }
}

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  crui::pointer finger{display};
  auto root = crui::mount<ui>(display.screen());
  check(root.has_value());
  app.step();
  const crui::obj button = root->get<"go">();

  a_widget_says_where_it_lies(button);
  a_widget_says_its_state(button);
  a_tap_is_one_click(app, finger, button);
  a_press_is_long_when_it_is_held_long(app, finger, button);
  a_stroke_follows_the_clock(app);
  a_stroke_of_no_time_still_arrives(app);
  a_finger_that_rests_leaves_later(app);
  a_pointer_arrives(app, finger);
  a_scenario_moves_the_finger(app, finger, button);
  return failures;
}
