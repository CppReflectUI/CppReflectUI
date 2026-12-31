// crui/gesture.hpp: a swipe gives its direction as a handler and as a wait, a hold gives its progress, and both
// follow LVGL's rules for scrolling. The pointer is fed sample by sample, one read of LVGL for each.
#include <crui/gesture.hpp>
#include <crui/computed.hpp>
#include <crui/crui.hpp>
#include <crui/pointer.hpp>
#include <crui/shown.hpp>

#include "check.hpp"
#include "full_heap.hpp"

#include <cstdio>
#include <type_traits>
#include <utility>

namespace {

using namespace crui::units;

int swipes = 0;
crui::swipe last_swipe = crui::swipe::left;
void on_swipe(crui::swipe direction) {
  ++swipes;
  last_swipe = direction;
}

// A page with a button, a list that scrolls up and down, and room below.
//! [page]
constexpr auto ui = crui::column(
    {.id = "page", .scroll_dir = "none", .size = {320 * px, 240 * px}, .on_swiped = &on_swipe},
    crui::button({.id = "ring", .ext_click_area = 4, .size = {100 * px, 40 * px}}),
    crui::box({.id = "scroller", .scroll_dir = "ver", .size = {300 * px, 100 * px}},
            crui::box({.id = "tall", .size = {300 * px, 400 * px}})),
    crui::box({.id = "quiet", .align = "bottom_right", .gesture_bubble = false, .size = {80 * px, 20 * px}}));
//! [page]

constinit crui::frame<320, 240> frame;

// A wait for a swipe: what it saw, and how many times it ended.
//! [waits]
int waited = 0;
crui::swipe waited_for = crui::swipe::left;
crui::task<> wait_for_a_swipe(crui::obj page) {
  waited_for = co_await crui::swiped(page);
  ++waited;
}
crui::task<> wait_for_left_or_right(crui::obj page) {
  waited_for = co_await crui::swiped<crui::swipe::left, crui::swipe::right>(page);
  ++waited;
}
//! [waits]

// A hold, and what it gave.
//! [hold]
crui::state<crui::percent> progress{crui::percent{0}};
int hold_result = -1;  // -1: not done, 0: false, 1: true
crui::task<> hold_the_ring(crui::obj ring, crui::duration time) {
  hold_result = co_await crui::hold(ring, time, progress) ? 1 : 0;
}
//! [hold]

// A wait for one direction only, a hold with no progress to show, and both as items of crui::first, whose
// handlers take what the wait gives or nothing.
crui::task<> wait_for_down(crui::obj page) {
  waited_for = co_await crui::swiped<crui::swipe::down>(page);
  ++waited;
}
crui::task<> hold_without_progress(crui::obj ring, crui::duration time) {
  hold_result = co_await crui::hold(ring, time) ? 1 : 0;
}
int first_result = 0;
crui::task<> swipe_or_hold_with_values(crui::obj page, crui::obj ring) {
  first_result = co_await crui::first(crui::swiped(page).then([](crui::swipe s) { return s == crui::swipe::right ? 1 : 2; }),
                                    crui::hold(ring, 200 * ms).then([](bool held) { return held ? 3 : 4; }));
}
crui::task<> swipe_or_hold_plain(crui::obj page, crui::obj ring) {
  first_result = co_await crui::first(crui::swiped(page).then([] { return 5; }), crui::hold(ring, 200 * ms).then([] { return 6; }));
}

crui::point middle(crui::obj widget) {
  lv_area_t at;
  lv_obj_get_coords(widget.raw(), &at);
  return {(at.x1 + at.x2) / 2, (at.y1 + at.y2) / 2};
}

// One read of LVGL, `40 ms` after the one before.
void read(crui::application& app) {
  app.advance(40 * ms);
  app.step();
}

// A finger down at `from`, then `steps` moves of `dx` and `dy` each, one read each, and up again.
void drag(crui::application& app, crui::pointer<>& mouse, crui::point from, std::int32_t dx, std::int32_t dy, int steps) {
  mouse.press(from);
  read(app);
  for (int i = 1; i <= steps; ++i) {
    mouse.move({from.x + dx * i, from.y + dy * i});
    read(app);
  }
  mouse.release();
  read(app);
}

// The thresholds are the pointer's: a swipe of 30 pixels at 2 pixels a read for a pointer that is told so, and no
// swipe of that kind for one with LVGL's defaults. A struct of other members is no gesture settings.
struct own_limits {
  crui::length swipe_distance = crui::length::px(30);
  crui::length swipe_speed = crui::length::px(2);
  crui::length scroll_limit = crui::length::px(10);
  crui::duration long_press = crui::duration{400};
};
static_assert(crui::gesture_settings<own_limits> && crui::gesture_settings<crui::gesture_limits>);
static_assert(!crui::gesture_settings<int> && !crui::gesture_settings<crui::point>);
static_assert(std::is_same_v<decltype(crui::pointer{std::declval<crui::display&>(), own_limits{}}), crui::pointer<16>>);

int ring_clicks = 0;
void count_click(lv_event_t*) { ++ring_clicks; }

void reset() {
  ring_clicks = 0;
  swipes = 0;
  waited = 0;
  hold_result = -1;
  progress.set(crui::percent{0});
}

// A swipe goes to the nearest widget that waits for it, so a wait above it sees nothing of what the page
// takes; and a widget that keeps gestures with no wait turns the swipes off for what lies in it.
void the_nearest_wait_gets_the_swipe(crui::application& app, crui::pointer<>& mouse, crui::obj quiet) {
  reset();
  auto holder = crui::screen_active().add<"obj">();
  check(crui::spawn(wait_for_a_swipe(crui::screen_active()), holder));
  drag(app, mouse, {160, 215}, 10, 0, 6);
  check(swipes == 1 && waited == 0);  // the page took it; the screen's wait still waits
  drag(app, mouse, middle(quiet), -10, 0, 6);
  check(swipes == 1 && waited == 0);  // turned off for the quiet widget: nobody sees it
  lv_obj_delete(holder.raw());
  lv_obj_set_gesture_bubble(crui::screen_active().raw(), true);
}

// Sixty pixels in six reads, in each direction, give one swipe of that direction.
void a_swipe_has_its_direction(crui::application& app, crui::pointer<>& mouse, crui::obj page) {
  const crui::point blank{160, 215};
  reset();
  drag(app, mouse, blank, 10, 0, 6);
  check(swipes == 1 && last_swipe == crui::swipe::right);
  drag(app, mouse, blank, -10, 0, 6);
  check(swipes == 2 && last_swipe == crui::swipe::left);
  drag(app, mouse, {160, 170}, 0, 10, 6);
  check(swipes == 3 && last_swipe == crui::swipe::down);
  drag(app, mouse, {160, 225}, 0, -10, 6);
  check(swipes == 4 && last_swipe == crui::swipe::up);
  (void)page;
}

// A swipe that starts on a button and is taken clicks nothing: LVGL would click the button on release, as for
// a tap. Taken by the page's .on_swiped, and by a wait; a tap still clicks.
void a_taken_swipe_clicks_nothing(crui::application& app, crui::pointer<>& mouse, crui::obj page, crui::obj ring) {
  lv_obj_add_event_cb(ring.raw(), &count_click, LV_EVENT_CLICKED, nullptr);  // C API
  reset();
  drag(app, mouse, middle(ring), 0, 0, 0);
  check(ring_clicks == 1 && swipes == 0);
  drag(app, mouse, middle(ring), 10, 0, 6);
  check(ring_clicks == 1 && swipes == 1);
  drag(app, mouse, middle(ring), -10, 0, 6);
  check(ring_clicks == 1 && swipes == 2);

  auto holder = page.add<"obj">();
  lv_obj_set_size(holder.raw(), 320, 240);  // C API
  auto button = holder.add<"button">();
  lv_obj_set_size(button.raw(), 100, 40);  // C API
  lv_obj_add_event_cb(button.raw(), &count_click, LV_EVENT_CLICKED, nullptr);  // C API
  read(app);
  reset();
  check(crui::spawn(wait_for_a_swipe(holder), holder));
  drag(app, mouse, middle(button), 10, 0, 6);
  check(waited == 1 && ring_clicks == 0 && swipes == 0);
  lv_obj_delete(holder.raw());
  read(app);
}

// A short drag, and a drag that is slow, are no swipe.
void the_limits_are_the_pointers(crui::application& app, crui::display& display) {
  reset();
  const crui::point blank{160, 215};
  {
    crui::pointer easy{display, own_limits{}};
    drag(app, easy, blank, 10, 0, 4);  // 40 px: a swipe for this pointer
    check(swipes == 1 && last_swipe == crui::swipe::right);
    drag(app, easy, blank, 2, 0, 20);  // 40 px at 2 px a read
    check(swipes == 2);
  }
  {
    crui::pointer strict{display, crui::gesture_limits{.swipe_distance = crui::length::px(100)}};
    drag(app, strict, blank, 10, 0, 8);  // 80 px: not enough for this one
    check(swipes == 2);
  }
  {
    crui::pointer plain{display};
    drag(app, plain, blank, 10, 0, 4);  // 40 px: LVGL's 50 px is not reached
    check(swipes == 2);
  }
}

void a_short_or_slow_drag_is_no_swipe(crui::application& app, crui::pointer<>& mouse) {
  const crui::point blank{160, 215};
  reset();
  drag(app, mouse, blank, 10, 0, 4);  // 40 px: under the distance
  check(swipes == 0);
  drag(app, mouse, blank, 2, 0, 40);  // 80 px, but 2 px a read: under the speed
  check(swipes == 0);
}

// A task that waits for a swipe gets its direction; a wait for two directions leaves the others alone.
void a_task_waits_for_a_swipe(crui::application& app, crui::pointer<>& mouse, crui::obj page) {
  const crui::point blank{160, 215};
  reset();
  check(crui::spawn(wait_for_a_swipe(page), page));
  drag(app, mouse, blank, 0, 10, 6);
  check(waited == 1 && waited_for == crui::swipe::down);

  reset();
  check(crui::spawn(wait_for_left_or_right(page), page));
  drag(app, mouse, {160, 225}, 0, -10, 6);  // up: not wanted
  check(waited == 0);
  drag(app, mouse, blank, -10, 0, 6);
  check(waited == 1 && waited_for == crui::swipe::left);
  check(!lv_obj_is_gesture_bubble(page.raw()));  // .on_swiped keeps the page's gestures for its whole life
}

// A list that scrolls up and down takes a vertical drag as a scroll, and gives no swipe for it. Across the
// list a swipe goes sideways.
void a_scroll_is_no_swipe(crui::application& app, crui::pointer<>& mouse, crui::obj scroller) {
  reset();
  const crui::point inside = middle(scroller);
  const auto before = lv_obj_get_scroll_y(scroller.raw());
  drag(app, mouse, inside, 0, -10, 6);
  check(lv_obj_get_scroll_y(scroller.raw()) > before);
  check(swipes == 0);
  drag(app, mouse, inside, 10, 0, 6);
  check(swipes == 1 && last_swipe == crui::swipe::right);
  lv_obj_scroll_to_y(scroller.raw(), 0, LV_ANIM_OFF);
}

// A hold that lasts its time gives true, with the progress at the full value.
void a_hold_that_lasts(crui::application& app, crui::pointer<>& mouse, crui::obj page, crui::obj ring) {
  reset();
  check(crui::spawn(hold_the_ring(ring, 1000 * ms), page));
  mouse.press(middle(ring));
  read(app);
  check(hold_result == -1);
  for (int i = 0; i < 12; ++i) read(app);  // 480 ms
  check(hold_result == -1 && progress.get().value > 30 && progress.get().value < 60);
  for (int i = 0; i < 20; ++i) read(app);  // past the second
  check(hold_result == 1 && progress.get().value == 100);
  mouse.release();
  read(app);
}

// A finger lifted before the time gives false, and the progress goes back to nothing.
void a_hold_that_is_cut_short(crui::application& app, crui::pointer<>& mouse, crui::obj page, crui::obj ring) {
  reset();
  check(crui::spawn(hold_the_ring(ring, 1000 * ms), page));
  mouse.press(middle(ring));
  for (int i = 0; i < 10; ++i) read(app);
  check(hold_result == -1 && progress.get().value > 0);
  mouse.release();
  read(app);
  check(hold_result == 0 && progress.get().value == 0);
  for (int i = 0; i < 40; ++i) read(app);
  check(hold_result == 0 && progress.get().value == 0);  // the animation is gone
}

// A drag that becomes a scroll ends the hold with false.
void a_hold_that_becomes_a_scroll(crui::application& app, crui::pointer<>& mouse, crui::obj page, crui::obj tall) {
  reset();
  check(crui::spawn(hold_the_ring(tall, 1000 * ms), page));
  drag(app, mouse, middle(crui::obj{lv_obj_get_parent(tall.raw())}), 0, -10, 6);
  for (int i = 0; i < 40; ++i) read(app);
  check(hold_result == 0 && progress.get().value == 0);
  lv_obj_scroll_to_y(lv_obj_get_parent(tall.raw()), 0, LV_ANIM_OFF);
}

// A task that ends with its owner leaves nothing: no handler on the widget, no animation.
void nothing_is_left(crui::application& app) {
  const auto round = [&] {
    auto owner = crui::screen_active().add<"obj">();
    auto button = owner.add<"button">();
    check(crui::spawn(hold_the_ring(button, 5000 * ms), owner));
    check(crui::spawn(wait_for_a_swipe(owner), owner));
    lv_obj_delete(owner.raw());
    read(app);
  };
  round();  // the first rounds may allocate or free what LVGL keeps
  round();
  const auto before = app.heap().used;
  round();
  check(app.heap().used == before);
}


// A wait for one direction leaves the others alone, also the ones before it in the enum.
void a_wait_for_one_direction(crui::application& app, crui::pointer<>& mouse, crui::obj page) {
  reset();
  check(crui::spawn(wait_for_down(page), page));
  drag(app, mouse, {160, 215}, -10, 0, 6);  // left
  drag(app, mouse, {160, 215}, 10, 0, 6);   // right
  drag(app, mouse, {160, 225}, 0, -10, 6);  // up
  check(waited == 0);
  drag(app, mouse, {160, 170}, 0, 10, 6);
  check(waited == 1 && waited_for == crui::swipe::down);
}

// A wait on a widget inside the page gets the swipe: the widget keeps it from the page while it waits, and
// gives it back when the wait ends, by a swipe or by its task's end, so the next swipe reaches the page again.
void a_wait_inside_the_page_gets_the_swipe(crui::application& app, crui::pointer<>& mouse, crui::obj tall) {
  reset();
  const crui::point inside = middle(crui::obj{lv_obj_get_parent(tall.raw())});
  auto holder = crui::screen_active().add<"obj">();
  check(crui::spawn(wait_for_a_swipe(tall), holder));
  check(!lv_obj_is_gesture_bubble(tall.raw()));
  drag(app, mouse, inside, 10, 0, 6);
  check(waited == 1 && waited_for == crui::swipe::right && swipes == 0);
  check(lv_obj_is_gesture_bubble(tall.raw()));
  drag(app, mouse, inside, 10, 0, 6);
  check(waited == 1 && swipes == 1);  // the page's .on_swiped
  check(crui::spawn(wait_for_a_swipe(tall), holder));
  lv_obj_delete(holder.raw());  // the task ends before a swipe
  check(lv_obj_is_gesture_bubble(tall.raw()));
}

// A finger that is down when the hold starts: the time runs from then, and the progress starts at nothing
// whatever it held before. The hold is long, so one read moves it by less than one percent.
void a_hold_that_starts_under_the_finger(crui::application& app, crui::pointer<>& mouse, crui::obj page, crui::obj ring) {
  reset();
  progress.set(crui::percent{50});
  mouse.press(middle(ring));
  read(app);
  check(crui::spawn(hold_the_ring(ring, 100000 * ms), page));
  check(progress.get().value == 0);
  read(app);
  check(hold_result == -1 && progress.get().value == 0);
  mouse.release();
  read(app);
  check(hold_result == 0);
}

// The form with no progress gives its answer as the other does.
void a_hold_without_progress(crui::application& app, crui::pointer<>& mouse, crui::obj page, crui::obj ring) {
  reset();
  check(crui::spawn(hold_without_progress(ring, 200 * ms), page));
  mouse.press(middle(ring));
  for (int i = 0; i < 8; ++i) read(app);
  check(hold_result == 1 && progress.get().value == 0);
  mouse.release();
  read(app);
}

// LVGL's release and loss of the press end the hold at once, before the next step of its animation; so does
// the pressed state going without either.
void the_end_of_a_press_ends_the_hold(crui::application& app, crui::pointer<>& mouse, crui::obj page, crui::obj ring) {
  for (const lv_event_code_t code : {LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST}) {
    reset();
    check(crui::spawn(hold_the_ring(ring, 1000 * ms), page));
    mouse.press(middle(ring));
    for (int i = 0; i < 4; ++i) read(app);
    check(hold_result == -1 && progress.get().value > 0);
    lv_obj_send_event(ring.raw(), code, nullptr);
    check(hold_result == 0 && progress.get().value == 0);
    mouse.release();
    read(app);
  }
  reset();
  check(crui::spawn(hold_the_ring(ring, 1000 * ms), page));
  mouse.press(middle(ring));
  for (int i = 0; i < 4; ++i) read(app);
  lv_obj_remove_state(ring.raw(), LV_STATE_PRESSED);
  read(app);
  check(hold_result == 0 && progress.get().value == 0);
  mouse.release();
  read(app);
}

// A second press while the finger is down does not start the time again.
void a_second_press_keeps_the_time(crui::application& app, crui::pointer<>& mouse, crui::obj page, crui::obj ring) {
  reset();
  check(crui::spawn(hold_the_ring(ring, 1000 * ms), page));
  mouse.press(middle(ring));
  for (int i = 0; i < 12; ++i) read(app);
  lv_obj_send_event(ring.raw(), LV_EVENT_PRESSED, nullptr);
  for (int i = 0; i < 16; ++i) read(app);  // past the second from the first press, not from the second
  check(hold_result == 1);
  mouse.release();
  read(app);
}

// In crui::first, a swipe and a hold give what their handlers return.
void waits_in_first(crui::application& app, crui::pointer<>& mouse, crui::obj page, crui::obj ring) {
  reset();
  check(crui::spawn(swipe_or_hold_with_values(page, ring), page));
  drag(app, mouse, {160, 215}, 10, 0, 6);
  check(first_result == 1);
  check(crui::spawn(swipe_or_hold_with_values(page, ring), page));
  mouse.press(middle(ring));
  for (int i = 0; i < 8; ++i) read(app);
  check(first_result == 3);
  mouse.release();
  read(app);
  check(crui::spawn(swipe_or_hold_plain(page, ring), page));
  drag(app, mouse, {160, 215}, -10, 0, 6);
  check(first_result == 5);
  check(crui::spawn(swipe_or_hold_plain(page, ring), page));
  mouse.press(middle(ring));
  for (int i = 0; i < 8; ++i) read(app);
  check(first_result == 6);
  mouse.release();
  read(app);
}

// A hold that ends with its widget leaves the progress at nothing, as a released one does.
void a_hold_whose_widget_is_deleted(crui::application& app, crui::pointer<>& mouse) {
  reset();
  auto button = crui::screen_active().add<"button">();
  lv_obj_set_size(button.raw(), 100, 40);  // C API
  read(app);
  check(crui::spawn(hold_the_ring(button, 1000 * ms), button));
  mouse.press(middle(button));
  for (int i = 0; i < 10; ++i) read(app);
  check(progress.get().value > 0);
  lv_obj_delete(button.raw());
  check(hold_result == -1 && progress.get().value == 0);
  mouse.release();
  read(app);
}

// A page of crui::shown that is switched away deletes the widget of the hold on it.
constinit crui::state other_page{false};
constexpr auto held_page = crui::button({.id = "key", .size = {100 * px, 48 * px}});
constexpr auto empty_page = crui::group();
constexpr auto pages = crui::group({.size = {320 * px, 240 * px}},
                                 crui::shown(other_page, crui::is<false>(held_page), crui::is<true>(empty_page)));

void a_hold_whose_page_is_left(crui::application& app, crui::pointer<>& mouse) {
  reset();
  auto tree = crui::mount<pages>(crui::screen_active());
  check(tree.has_value());
  read(app);
  lv_obj_t* key = lv_obj_get_child(tree->root().raw(), 0);  // C API: the page is its button
  check(crui::spawn(hold_the_ring(crui::obj{key}, 1000 * ms), crui::obj{key}));
  mouse.press(middle(crui::obj{key}));
  for (int i = 0; i < 10; ++i) read(app);
  check(progress.get().value > 0);
  other_page = true;
  for (int i = 0; i < 2; ++i) read(app);
  check(hold_result == -1 && progress.get().value == 0);
  mouse.release();
  read(app);
}

// A hold that loses in crui::first leaves the progress at nothing too.
crui::task<> hold_or_give_up(crui::obj ring) {
  first_result = co_await crui::first(crui::sleep(400 * ms).then([] { return 7; }),
                                    crui::hold(ring, 1000 * ms, progress).then([] { return 8; }));
}

void a_hold_that_loses(crui::application& app, crui::pointer<>& mouse, crui::obj page, crui::obj ring) {
  reset();
  first_result = 0;
  check(crui::spawn(hold_or_give_up(ring), page));
  mouse.press(middle(ring));
  for (int i = 0; i < 5; ++i) read(app);
  check(progress.get().value > 0);
  for (int i = 0; i < 10; ++i) read(app);
  check(first_result == 7 && progress.get().value == 0);
  mouse.release();
  read(app);
}

// A watcher of the progress may delete the widget while the time runs: the reset then runs inside the step
// that moved the progress.
// What was freed is written over at once, so that code which goes on in it fails.
lv_obj_t* to_delete = nullptr;
void delete_and_write_over() {
  if (to_delete == nullptr) return;
  lv_obj_delete(std::exchange(to_delete, nullptr));
  write_over_what_is_free();
}
void delete_past_a_third(crui::percent done) {
  if (done.value > 30) delete_and_write_over();
}
constinit crui::effect deleter{&delete_past_a_third, progress};

void a_watcher_of_the_progress_deletes_the_widget(crui::application& app, crui::pointer<>& mouse) {
  reset();
  auto button = crui::screen_active().add<"button">();
  lv_obj_set_size(button.raw(), 100, 48);  // C API
  read(app);
  check(crui::spawn(hold_the_ring(button, 1000 * ms), button));
  mouse.press(middle(button));
  to_delete = button.raw();
  deleter.start();
  for (int i = 0; i < 30; ++i) read(app);
  deleter.reset();
  check(to_delete == nullptr && hold_result == -1 && progress.get().value == 0);
  mouse.release();
  read(app);
}

// The watcher may delete the held widget when the progress goes back to nothing, however the hold was ended:
// by another wait of crui::first, or with the owner of its task.
void delete_at_nothing(crui::percent done) {
  if (done.value == 0) delete_and_write_over();
}
constinit crui::effect deleter_at_nothing{&delete_at_nothing, progress};

crui::task<> hold_a_while_or_give_up(crui::obj ring) {
  co_await crui::first(crui::sleep(400 * ms), crui::hold(ring, 1000 * ms, progress));
  co_await crui::sleep(10000 * ms);  // the task lives on, unless its widget goes
  ++waited;
}

void a_lost_hold_whose_watcher_deletes_the_widget(crui::application& app, crui::pointer<>& mouse) {
  reset();
  auto owner = crui::screen_active().add<"obj">();
  auto button = crui::screen_active().add<"button">();
  lv_obj_set_size(button.raw(), 100, 48);    // C API
  lv_obj_set_pos(button.raw(), 200, 180);    // C API
  read(app);
  const auto before = app.heap().used;
  check(crui::spawn(hold_a_while_or_give_up(button), owner));
  mouse.press(middle(button));
  for (int i = 0; i < 5; ++i) read(app);
  check(progress.get().value > 0);
  to_delete = button.raw();
  deleter_at_nothing.start();  // the progress is above nothing: not yet
  for (int i = 0; i < 10; ++i) read(app);
  deleter_at_nothing.reset();
  check(to_delete == nullptr && waited == 0 && progress.get().value == 0 && app.heap().used < before);
  mouse.release();
  read(app);
  lv_obj_delete(owner.raw());
}

void an_ended_task_whose_watcher_deletes_the_widget(crui::application& app, crui::pointer<>& mouse) {
  reset();
  auto owner = crui::screen_active().add<"obj">();
  auto button = crui::screen_active().add<"button">();
  lv_obj_set_size(button.raw(), 100, 48);    // C API
  lv_obj_set_pos(button.raw(), 200, 180);    // C API
  read(app);
  check(crui::spawn(hold_the_ring(button, 1000 * ms), owner));
  mouse.press(middle(button));
  for (int i = 0; i < 5; ++i) read(app);
  check(progress.get().value > 0);
  to_delete = button.raw();
  deleter_at_nothing.start();
  lv_obj_delete(owner.raw());
  read(app);
  deleter_at_nothing.reset();
  check(to_delete == nullptr && hold_result == -1 && progress.get().value == 0);
  mouse.release();
  read(app);
}

// The same for a finger that is lifted: the widget goes, and its task with it, before it goes on.
void a_lifted_hold_whose_watcher_deletes_the_widget(crui::application& app, crui::pointer<>& mouse) {
  reset();
  auto button = crui::screen_active().add<"button">();
  lv_obj_set_size(button.raw(), 100, 48);    // C API
  lv_obj_set_pos(button.raw(), 200, 180);    // C API
  read(app);
  check(crui::spawn(hold_the_ring(button, 1000 * ms), button));
  mouse.press(middle(button));
  for (int i = 0; i < 5; ++i) read(app);
  to_delete = button.raw();
  deleter_at_nothing.start();
  mouse.release();
  read(app);
  deleter_at_nothing.reset();
  check(to_delete == nullptr && hold_result == -1 && progress.get().value == 0);
}

// A progress that lives in the task itself goes with it: nothing is written to it afterwards.
crui::task<> hold_with_its_own_progress(crui::obj ring) {
  crui::state<crui::percent> own{crui::percent{0}};
  co_await crui::hold(ring, 1000 * ms, own);
}

void a_hold_whose_progress_goes_with_its_task(crui::application& app, crui::pointer<>& mouse, crui::obj ring) {
  reset();
  const auto round = [&] {
    auto owner = crui::screen_active().add<"obj">();
    check(crui::spawn(hold_with_its_own_progress(ring), owner));
    mouse.press(middle(ring));
    for (int i = 0; i < 5; ++i) read(app);
    lv_obj_delete(owner.raw());
    mouse.release();
    read(app);
  };
  round();  // the first rounds may allocate or free what LVGL keeps
  round();
  const auto before = app.heap().used;
  round();
  check(app.heap().used == before);
}

// A wait whose task ends with its owner leaves no handler and no animation on a widget that stays.
void a_wait_that_ends_leaves_its_widget_alone(crui::application& app, crui::pointer<>& mouse, crui::obj ring) {
  reset();
  const auto handlers = lv_obj_get_event_count(ring.raw());
  auto owner = crui::screen_active().add<"obj">();
  mouse.press(middle(ring));
  read(app);
  check(crui::spawn(hold_the_ring(ring, 1000 * ms), owner));
  check(crui::spawn(wait_for_a_swipe(ring), owner));
  read(app);
  check(progress.get().value > 0 && lv_obj_get_event_count(ring.raw()) > handlers);
  lv_obj_delete(owner.raw());
  for (int i = 0; i < 4; ++i) read(app);
  check(progress.get().value == 0 && lv_obj_get_event_count(ring.raw()) == handlers);
  mouse.release();
  read(app);
}

}  // namespace

// A handler of .on_swiped needs no parameter: one that takes nothing, and one that takes the event, hear
// the swipe as the one that takes its direction does, keep their widget's gestures and hold the click back.
int plain_swipes = 0;
int event_swipes = 0;
void swiped_plainly() { ++plain_swipes; }
void swiped_with_event(crui::event) { ++event_swipes; }

constexpr auto other_handlers = crui::group(
    {.size = {320 * px, 240 * px}},
    crui::box({.id = "plain", .scroll_dir = "none", .size = {320 * px, 100 * px}, .on_swiped = &swiped_plainly},
              crui::button({.id = "inside", .size = {100 * px, 48 * px}})),
    crui::box({.id = "event", .scroll_dir = "none", .size = {320 * px, 100 * px}, .y = 120 * px, .on_swiped = &swiped_with_event}),
    // A handler that takes the steps of a turn is none of a swipe: nothing could call it, so its widget
    // takes no swipe away from the widgets around it.
    crui::box({.id = "turn", .size = {20 * px, 20 * px}, .y = 220 * px, .on_swiped = [](crui::counter) {}}));

void any_handler_hears_a_swipe(crui::application& app, crui::pointer<>& mouse, crui::obj screen) {
  auto tree = crui::mount<other_handlers>(screen);
  check(tree.has_value());
  if (!tree) return;
  read(app);
  const crui::obj plain = tree->get<"plain">();
  const crui::obj with_event = tree->get<"event">();
  const crui::obj inside = tree->get<"inside">();
  check(!lv_obj_is_gesture_bubble(plain.raw()) && !lv_obj_is_gesture_bubble(with_event.raw()));
  check(lv_obj_is_gesture_bubble(tree->get<"turn">().raw()));
  lv_obj_add_event_cb(inside.raw(), &count_click, LV_EVENT_CLICKED, nullptr);  // C API
  reset();
  drag(app, mouse, {160, 80}, 10, 0, 6);
  check(plain_swipes == 1 && event_swipes == 0);
  drag(app, mouse, {160, 170}, -10, 0, 6);
  check(plain_swipes == 1 && event_swipes == 1);
  drag(app, mouse, middle(inside), 10, 0, 6);  // begins on the button: the swipe is taken, and clicks nothing
  check(plain_swipes == 2 && ring_clicks == 0);
  // The same at run time: a handler set later keeps its widget's gestures too.
  crui::view<"obj"> late = tree->get<"inside">();
  late.set({.on_swiped = &swiped_plainly});
  check(!lv_obj_is_gesture_bubble(inside.raw()));
  drag(app, mouse, middle(inside), 10, 0, 6);
  check(plain_swipes == 3);
  tree->unmount();
  read(app);
}

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  crui::pointer mouse{display};
  read(app);  // the layout: the widgets get their places

  auto page = root->get<"page">();
  a_swipe_has_its_direction(app, mouse, page);
  the_nearest_wait_gets_the_swipe(app, mouse, root->get<"quiet">());
  a_short_or_slow_drag_is_no_swipe(app, mouse);
  the_limits_are_the_pointers(app, display);
  a_task_waits_for_a_swipe(app, mouse, page);
  a_taken_swipe_clicks_nothing(app, mouse, page, root->get<"ring">());
  a_scroll_is_no_swipe(app, mouse, root->get<"scroller">());
  a_hold_that_lasts(app, mouse, page, root->get<"ring">());
  a_hold_that_is_cut_short(app, mouse, page, root->get<"ring">());
  a_hold_that_becomes_a_scroll(app, mouse, page, root->get<"tall">());
  nothing_is_left(app);
  a_wait_for_one_direction(app, mouse, page);
  a_wait_inside_the_page_gets_the_swipe(app, mouse, root->get<"tall">());
  a_hold_that_starts_under_the_finger(app, mouse, page, root->get<"ring">());
  a_hold_without_progress(app, mouse, page, root->get<"ring">());
  the_end_of_a_press_ends_the_hold(app, mouse, page, root->get<"ring">());
  a_second_press_keeps_the_time(app, mouse, page, root->get<"ring">());
  waits_in_first(app, mouse, page, root->get<"ring">());
  a_wait_that_ends_leaves_its_widget_alone(app, mouse, root->get<"ring">());
  a_hold_whose_widget_is_deleted(app, mouse);
  a_hold_whose_page_is_left(app, mouse);
  a_hold_that_loses(app, mouse, page, root->get<"ring">());
  a_watcher_of_the_progress_deletes_the_widget(app, mouse);
  a_lost_hold_whose_watcher_deletes_the_widget(app, mouse);
  an_ended_task_whose_watcher_deletes_the_widget(app, mouse);
  a_lifted_hold_whose_watcher_deletes_the_widget(app, mouse);
  a_hold_whose_progress_goes_with_its_task(app, mouse, root->get<"ring">());
  any_handler_hears_a_swipe(app, mouse, display.screen());

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
