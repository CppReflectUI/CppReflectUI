// crui::dragged: states follow the finger while it is down on a widget, a tap stays a tap, and the wait gives
// the speed the finger left with. The pointer is fed sample by sample, one read of LVGL for each.
#include <crui/gesture.hpp>
#include <crui/crui.hpp>
#include <crui/pointer.hpp>

#include "check.hpp"

#include <cstdint>
#include <cstdio>
#include <string_view>

namespace {

using namespace crui::units;

int tile_clicks = 0;
void count_click() { ++tile_clicks; }

// A grid with a tile in it, a list that scrolls up and down, and room beside them.
//! [page]
constexpr auto ui = crui::group(
    {.id = "page", .scroll_dir = "none", .size = {320 * px, 240 * px}},
    crui::group({.id = "grid", .scroll_dir = "none", .size = {200 * px, 120 * px}},
                crui::button({.id = "tile", .size = {80 * px, 60 * px}, .on_clicked = &count_click})),
    crui::group({.id = "scroller", .scroll_dir = "ver", .size = {100 * px, 100 * px}, .x = 210 * px},
                crui::group({.id = "tall", .size = {100 * px, 400 * px}})));
//! [page]

constinit crui::frame<320, 240> frame;

//! [wait]
constexpr int pan_start = 100;
constexpr int pan_last = 400;
constexpr int level_last = 50;

// How far the view has gone over the grid, sideways, and a level that the finger raises and lowers.
constinit crui::state<crui::length> pan{pan_start * px};
constinit crui::state<crui::counter> level{crui::counter{0}};

int drags = 0;
crui::drag_speed left_at{};
crui::task<> follow_the_finger(crui::obj grid) {
  left_at = co_await crui::dragged(grid, {.x = crui::against_finger(pan, 0 * px, pan_last * px),
                                          .y = crui::with_finger(level, crui::counter{0}, crui::counter{level_last})});
  ++drags;
}
//! [wait]

crui::task<> follow_sideways(crui::obj grid) {
  left_at = co_await crui::dragged(grid, {.x = crui::against_finger(pan, 0 * px, pan_last * px)});
  ++drags;
}

crui::task<> follow_level(crui::obj grid) {
  left_at = co_await crui::dragged(grid, {.y = crui::with_finger(level, crui::counter{0}, crui::counter{level_last})});
  ++drags;
}

crui::task<> follow_up_and_down(crui::obj grid) {
  left_at = co_await crui::dragged(grid, {.y = crui::against_finger(pan, 0 * px, pan_last * px)});
  ++drags;
}

crui::task<> follow_after(crui::obj grid, crui::length way) {
  left_at = co_await crui::dragged(grid, {.starts_after = way, .x = crui::against_finger(pan, 0 * px, pan_last * px)});
  ++drags;
}

int first_result = 0;
constexpr int short_wait_ms = 200;  // longer than the three reads in which a drag begins
crui::task<> drag_or_short_time(crui::obj grid) {
  first_result = co_await crui::first(
      crui::dragged(grid, {.x = crui::against_finger(pan, 0 * px, pan_last * px)}).then([] { return 6; }),
      crui::sleep(short_wait_ms * ms).then([] { return 7; }));
}

// A share that may be negative, and a task whose states live in the task itself.
constinit crui::state<crui::length> share{crui::length{-5 * pct}};
crui::task<> follow_the_share(crui::obj grid) {
  co_await crui::dragged(grid, {.x = crui::with_finger(share, crui::length{-10 * pct}, crui::length{10 * pct})});
  ++drags;
}

constinit lv_obj_t* ends_the_task = nullptr;
void end_the_task(crui::length now) {
  if (now.raw() != 0 && ends_the_task != nullptr) lv_obj_delete(std::exchange(ends_the_task, nullptr));
}
int seen_down = 0;
void count_down(crui::length) { ++seen_down; }
crui::task<> follow_with_its_own_states(crui::obj grid) {
  crui::state<crui::length> across{0 * px};
  crui::state<crui::length> down_the_page{0 * px};
  crui::effect ends{&end_the_task, across};
  crui::effect counts{&count_down, down_the_page};
  check(ends.start() && counts.start());
  co_await crui::dragged(grid, {.x = crui::with_finger(across, 0 * px, pan_last * px),
                                .y = crui::with_finger(down_the_page, 0 * px, pan_last * px)});
  ++drags;
}

crui::task<> drag_or_time(crui::obj grid) {
  first_result = co_await crui::first(
      crui::dragged(grid, {.x = crui::against_finger(pan, 0 * px, pan_last * px)}).then([](crui::drag_speed s) {
        return s.x.value < 0 ? 1 : 2;
      }),
      crui::sleep(10000 * ms).then([] { return 3; }));
}
crui::task<> drag_or_time_plain(crui::obj grid) {
  first_result = co_await crui::first(
      crui::dragged(grid, {.x = crui::against_finger(pan, 0 * px, pan_last * px)}).then([] { return 4; }),
      crui::sleep(10000 * ms).then([] { return 5; }));
}

crui::point middle(crui::obj widget) {
  lv_area_t at;
  lv_obj_get_coords(widget.raw(), &at);
  return {(at.x1 + at.x2) / 2, (at.y1 + at.y2) / 2};
}

constexpr int read_ms = 40;

// One read of LVGL, `read_ms` after the one before.
void read(crui::application& app) {
  app.advance(read_ms * ms);
  app.step();
}

void move(crui::application& app, crui::pointer<>& mouse, crui::point to) {
  mouse.move(to);
  read(app);
}

void down(crui::application& app, crui::pointer<>& mouse, crui::point at) {
  mouse.press(at);
  read(app);
}

void up(crui::application& app, crui::pointer<>& mouse) {
  mouse.release();
  read(app);
}

void reset() {
  tile_clicks = 0;
  drags = 0;
  left_at = {};
  pan = pan_start * px;
  level = crui::counter{0};
}

// What a task of a test belongs to: a widget that no press finds.
crui::obj owner() {
  auto holder = crui::screen_active().add<"obj">();
  lv_obj_set_hidden(holder.raw(), true);
  return holder;
}

bool pressed(crui::obj widget) { return lv_obj_has_state(widget.raw(), LV_STATE_PRESSED); }

// The states follow the finger once it has gone 10 pixels, from where it came down; the tile is then no
// longer pressed and gets no click, and the wait ends when the finger leaves.
void a_drag_moves_its_states(crui::application& app, crui::pointer<>& mouse, crui::obj grid, crui::obj tile) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_the_finger(grid), holder));
  const crui::point from = middle(tile);
  down(app, mouse, from);
  check(pressed(tile));
  move(app, mouse, {from.x + 5, from.y + 2});
  move(app, mouse, {from.x + 9, from.y + 4});
  check(pan.get() == pan_start * px && level.get() == crui::counter{0} && pressed(tile));  // a tap so far
  move(app, mouse, {from.x + 12, from.y + 6});
  check(pan.get() == pan_start * px && pressed(tile));  // past the limit: LVGL may still take it as a scroll
  read(app);
  check(pan.get() == (pan_start - 12) * px && level.get() == crui::counter{6});  // the whole way, both directions
  check(!pressed(tile) && drags == 0);
  move(app, mouse, {from.x + 2, from.y + 20});  // back: a drag goes on however close the finger comes
  check(pan.get() == (pan_start - 2) * px && level.get() == crui::counter{20});
  up(app, mouse);
  check(drags == 1 && tile_clicks == 0);
  // The wait is over: a drag moves nothing more, and the tile is clicked again.
  down(app, mouse, from);
  move(app, mouse, {from.x + 30, from.y});
  up(app, mouse);
  check(pan.get() == (pan_start - 2) * px && drags == 1 && tile_clicks == 1);
  down(app, mouse, from);
  up(app, mouse);
  check(tile_clicks == 2);
  lv_obj_delete(holder.raw());
}

// A press that stays within the limit is a tap: the tile is clicked, and the wait goes on to the next press.
void a_tap_stays_a_tap(crui::application& app, crui::pointer<>& mouse, crui::obj grid, crui::obj tile) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_the_finger(grid), holder));
  const crui::point from = middle(tile);
  down(app, mouse, from);
  move(app, mouse, {from.x + 9, from.y});
  read(app);
  up(app, mouse);
  check(tile_clicks == 1 && drags == 0 && pan.get() == pan_start * px);
  down(app, mouse, from);
  move(app, mouse, {from.x + 10, from.y});  // the limit itself is a drag
  read(app);
  check(pan.get() == (pan_start - 10) * px);
  up(app, mouse);
  check(tile_clicks == 1 && drags == 1);
  lv_obj_delete(holder.raw());
}

// A state stops at its limits while the finger goes on, and comes back as soon as the finger does.
void a_state_stays_between_its_limits(crui::application& app, crui::pointer<>& mouse, crui::obj grid, crui::obj tile) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_the_finger(grid), holder));
  const crui::point from = middle(tile);
  down(app, mouse, from);
  move(app, mouse, {from.x + pan_start + 40, from.y - 30});
  read(app);
  check(pan.get() == 0 * px && level.get() == crui::counter{0});
  move(app, mouse, {from.x + pan_start + 30, from.y + level_last + 30});
  check(pan.get() == 10 * px && level.get() == crui::counter{level_last});
  up(app, mouse);
  check(drags == 1);
  lv_obj_delete(holder.raw());
}

// A direction with no state starts no drag: the press stays a tap however far the finger goes that way.
void a_direction_with_no_state_drags_nothing(crui::application& app, crui::pointer<>& mouse, crui::obj grid, crui::obj tile) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_sideways(grid), holder));
  const crui::point from = middle(tile);
  down(app, mouse, from);
  move(app, mouse, {from.x + 4, from.y + 25});
  read(app);
  check(pan.get() == pan_start * px && pressed(tile));
  up(app, mouse);
  check(drags == 0 && tile_clicks == 1);
  lv_obj_delete(holder.raw());
}

// The wait gives how fast each state moved when the finger left: its number for one second.
void the_wait_gives_the_speed(crui::application& app, crui::pointer<>& mouse, crui::obj grid, crui::obj tile) {
  constexpr int step = 10;
  constexpr int per_second = step * 1000 / read_ms;
  reset();
  auto holder = owner();
  check(crui::spawn(follow_the_finger(grid), holder));
  const crui::point from = middle(tile);
  down(app, mouse, from);
  for (int i = 1; i <= 6; ++i) move(app, mouse, {from.x + step * i, from.y - step * i});
  up(app, mouse);
  check(drags == 1 && left_at.x.value == -per_second && left_at.y.value == -per_second);

  // A finger that rests before it leaves has no speed.
  reset();
  check(crui::spawn(follow_the_finger(grid), holder));
  down(app, mouse, from);
  for (int i = 1; i <= 3; ++i) move(app, mouse, {from.x - step * i, from.y});
  for (int i = 0; i < 6; ++i) read(app);
  up(app, mouse);
  check(drags == 1 && left_at.x.value == 0 && left_at.y.value == 0);

  // The other way, and only the last reads count: a slow start does not slow a fast end.
  reset();
  check(crui::spawn(follow_the_finger(grid), holder));
  down(app, mouse, from);
  for (int i = 1; i <= 12; ++i) move(app, mouse, {from.x - i, from.y});
  for (int i = 1; i <= 5; ++i) move(app, mouse, {from.x - 12 - step * i, from.y + step * i});
  up(app, mouse);
  check(drags == 1 && left_at.x.value == per_second && left_at.y.value == per_second);
  lv_obj_delete(holder.raw());
}

// A press outside the widget is not followed, and a press that LVGL takes as a scroll is no drag.
void only_a_press_on_the_widget_drags(crui::application& app, crui::pointer<>& mouse, crui::obj grid, crui::obj scroller,
                                      crui::obj tall) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_the_finger(grid), holder));
  down(app, mouse, {160, 200});  // the page, below the grid
  move(app, mouse, {120, 200});
  up(app, mouse);
  check(drags == 0 && pan.get() == pan_start * px);
  lv_obj_delete(holder.raw());

  auto inner = owner();
  check(crui::spawn(follow_the_finger(tall), inner));
  const crui::point from = middle(scroller);
  down(app, mouse, from);
  for (int i = 1; i <= 4; ++i) move(app, mouse, {from.x, from.y - 12 * i});
  up(app, mouse);
  check(drags == 0 && level.get() == crui::counter{0} && lv_obj_get_scroll_y(lv_obj_get_parent(tall.raw())) > 0);
  lv_obj_scroll_to_y(lv_obj_get_parent(tall.raw()), 0, LV_ANIM_OFF);
  lv_obj_delete(inner.raw());
  for (int i = 0; i < 30; ++i) read(app);  // the throw of the scroll runs out
}

// The way after which a press is a drag is the wait's own.
void the_limit_is_the_waits(crui::application& app, crui::pointer<>& mouse, crui::obj grid, crui::obj tile) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_after(grid, 30 * px), holder));
  const crui::point from = middle(tile);
  down(app, mouse, from);
  move(app, mouse, {from.x - 29, from.y});
  read(app);
  check(pan.get() == pan_start * px);
  move(app, mouse, {from.x - 30, from.y});
  read(app);
  check(pan.get() == (pan_start + 30) * px);
  up(app, mouse);
  check(drags == 1);
  lv_obj_delete(holder.raw());
}

// A press that is taken from its widget while it is dragged (a swipe that something else took) ends the drag
// as a release does.
void a_lost_press_ends_the_drag(crui::application& app, crui::pointer<>& mouse, crui::obj grid, crui::obj tile) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_the_finger(grid), holder));
  const crui::point from = middle(tile);
  down(app, mouse, from);
  move(app, mouse, {from.x - 20, from.y});
  read(app);
  for (lv_indev_t* i = lv_indev_get_next(nullptr); i != nullptr; i = lv_indev_get_next(i)) lv_indev_wait_release(i);
  move(app, mouse, {from.x - 40, from.y});
  check(pan.get() == (pan_start + 20) * px && drags == 0);  // LVGL sends nothing until the finger leaves
  up(app, mouse);
  check(drags == 1 && tile_clicks == 0);
  down(app, mouse, from);
  up(app, mouse);
  check(tile_clicks == 1);  // nothing of the drag eats a later click
  lv_obj_delete(holder.raw());
}

// The widget under the finger may be deleted while it is dragged, with the dragged widget still there: the
// drag ends as a lost press does, and the wait with it.
void the_pressed_widget_may_go_while_it_is_dragged(crui::application& app, crui::pointer<>& mouse, crui::obj grid,
                                                   crui::obj tile) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_the_finger(grid), holder));
  lv_obj_t* cover = lv_obj_create(grid.raw());  // over the tile, and under the finger
  lv_obj_set_scroll_dir(cover, LV_DIR_NONE);
  lv_obj_set_size(cover, lv_obj_get_width(tile.raw()), lv_obj_get_height(tile.raw()));
  read(app);
  const crui::point from = middle(tile);
  down(app, mouse, from);
  move(app, mouse, {from.x - 20, from.y});
  move(app, mouse, {from.x - 30, from.y});
  check(pan.get() == (pan_start + 30) * px && drags == 0);
  lv_obj_delete(cover);
  check(drags == 1);
  move(app, mouse, {from.x - 50, from.y});
  up(app, mouse);
  check(pan.get() == (pan_start + 30) * px && drags == 1 && tile_clicks == 0);
  down(app, mouse, from);
  up(app, mouse);
  check(tile_clicks == 1);
  lv_obj_delete(holder.raw());
}

// Every wait whose widget holds the pressed one follows the press: a drag up and down of a widget and a drag
// sideways of the widget around it both go on, each with its own state.
void every_wait_over_the_press_follows(crui::application& app, crui::pointer<>& mouse, crui::obj page, crui::obj grid,
                                       crui::obj tile) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_sideways(page), holder));
  check(crui::spawn(follow_level(grid), holder));
  const crui::point from = middle(tile);
  down(app, mouse, from);
  move(app, mouse, {from.x - 20, from.y + 20});
  move(app, mouse, {from.x - 30, from.y + 25});
  check(pan.get() == (pan_start + 30) * px && level.get() == crui::counter{25});
  up(app, mouse);
  check(drags == 2);
  lv_obj_delete(holder.raw());
}

// LVGL sends a single click to the widget itself, past the pointer: a drag holds that back too, and the
// next tap has it again.
int single_clicks = 0;
void a_drag_is_no_single_click(crui::application& app, crui::pointer<>& mouse, crui::obj grid, crui::obj tile) {
  reset();
  single_clicks = 0;
  lv_event_dsc_t* counts = lv_obj_add_event_cb(tile.raw(), [](lv_event_t*) { ++single_clicks; }, LV_EVENT_SINGLE_CLICKED, nullptr);
  auto holder = owner();
  check(crui::spawn(follow_the_finger(grid), holder));
  const crui::point from = middle(tile);
  down(app, mouse, from);
  move(app, mouse, {from.x - 20, from.y});
  move(app, mouse, {from.x - 30, from.y});
  up(app, mouse);
  check(drags == 1 && tile_clicks == 0 && single_clicks == 0);
  app.advance(1000 * ms);  // not a double click
  down(app, mouse, from);
  up(app, mouse);
  check(tile_clicks == 1 && single_clicks == 1);
  lv_obj_remove_event_dsc(tile.raw(), counts);
  lv_obj_delete(holder.raw());
}

// A wait that ends while the finger still drags (an item of crui::first that lost) leaves no click behind:
// the release of a press that was dragged clicks nothing.
void a_wait_that_ends_in_a_drag_leaves_no_click(crui::application& app, crui::pointer<>& mouse, crui::obj grid, crui::obj tile) {
  reset();
  first_result = 0;
  auto holder = owner();
  check(crui::spawn(drag_or_short_time(grid), holder));
  const crui::point from = middle(tile);
  down(app, mouse, from);
  move(app, mouse, {from.x - 20, from.y});
  move(app, mouse, {from.x - 30, from.y});
  check(first_result == 0 && pan.get() == (pan_start + 30) * px);
  for (int i = 0; i * read_ms <= short_wait_ms; ++i) read(app);
  check(first_result == 7);
  up(app, mouse);
  check(tile_clicks == 0);
  down(app, mouse, from);
  up(app, mouse);
  check(tile_clicks == 1);
  lv_obj_delete(holder.raw());
}

// Only the pointer whose press is followed moves the states and ends the drag: a second pointer on the
// same widget does neither.
void a_second_pointer_is_not_the_drag(crui::application& app, crui::pointer<>& mouse, crui::pointer<>& other, crui::obj grid,
                                      crui::obj tile) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_sideways(grid), holder));
  const crui::point from = middle(tile);
  down(app, mouse, from);
  move(app, mouse, {from.x - 20, from.y});
  move(app, mouse, {from.x - 30, from.y});
  check(pan.get() == (pan_start + 30) * px);
  down(app, other, from);
  move(app, other, {from.x + 40, from.y});
  move(app, other, {from.x + 80, from.y});
  check(pan.get() == (pan_start + 30) * px);
  up(app, other);
  check(drags == 0);
  move(app, mouse, {from.x - 40, from.y});
  check(pan.get() == (pan_start + 40) * px);
  up(app, mouse);
  check(drags == 1);
  lv_obj_delete(holder.raw());
}

// A press that is dragged is no swipe: a widget around the dragged one that takes swipes (as .on_swiped
// does, which ends the press) gets none while the drag follows the finger, however far and fast it goes.
// A swipe in a direction that nothing follows is still a swipe.
int swipes_taken = 0;
constexpr int long_pull = 16;  // reads of 12 px: far past the 50 px at which LVGL sees a swipe
constexpr int a_read = 12;
void a_drag_is_no_swipe(crui::application& app, crui::pointer<>& mouse, crui::obj page, crui::obj grid, crui::obj tile) {
  reset();
  swipes_taken = 0;
  lv_obj_set_gesture_bubble(page.raw(), false);
  lv_event_dsc_t* takes = lv_obj_add_event_cb(
      page.raw(),
      [](lv_event_t*) {
        ++swipes_taken;
        lv_indev_wait_release(lv_indev_active());
      },
      LV_EVENT_GESTURE, nullptr);
  auto holder = owner();
  check(crui::spawn(follow_up_and_down(grid), holder));
  const crui::point from = middle(tile);
  down(app, mouse, from);
  for (int i = 1; i <= long_pull; ++i) move(app, mouse, {from.x, from.y - a_read * i});
  check(pan.get() == (pan_start + long_pull * a_read) * px && swipes_taken == 0);
  up(app, mouse);
  check(drags == 1 && lv_obj_is_gesture_bubble(tile.raw()));
  down(app, mouse, from);
  for (int i = 1; i <= long_pull / 2; ++i) move(app, mouse, {from.x + a_read * i, from.y});
  up(app, mouse);
  check(swipes_taken == 1 && drags == 1);
  lv_obj_remove_event_dsc(page.raw(), takes);
  lv_obj_set_gesture_bubble(page.raw(), true);
  lv_obj_delete(holder.raw());
}

// A percentage counts with its sign: a share below nothing goes through nothing as the finger moves.
void a_percentage_goes_through_zero(crui::application& app, crui::pointer<>& mouse, crui::obj grid, crui::obj tile) {
  reset();
  share = crui::length{-5 * pct};
  auto holder = owner();
  check(crui::spawn(follow_the_share(grid), holder));
  const crui::point from = middle(tile);
  down(app, mouse, from);
  move(app, mouse, {from.x + 12, from.y});
  move(app, mouse, {from.x + 13, from.y});
  check(share.get() == crui::length{8 * pct});
  move(app, mouse, {from.x + 60, from.y});
  check(share.get() == crui::length{10 * pct});
  move(app, mouse, {from.x - 60, from.y});
  check(share.get() == crui::length{-10 * pct});
  up(app, mouse);
  check(drags == 1);
  lv_obj_delete(holder.raw());
}

// The states of a drag may live in the task, and a watcher of the first may end the task: the second is
// then not moved, because it is gone.
void a_state_of_the_task_may_end_the_task(crui::application& app, crui::pointer<>& mouse, crui::obj grid, crui::obj tile) {
  reset();
  seen_down = 0;
  auto holder = owner();
  check(crui::spawn(follow_with_its_own_states(grid), holder));
  ends_the_task = holder.raw();
  const int at_the_start = seen_down;
  const crui::point from = middle(tile);
  down(app, mouse, from);
  move(app, mouse, {from.x + 20, from.y + 20});
  move(app, mouse, {from.x + 30, from.y + 30});
  check(ends_the_task == nullptr && drags == 0 && seen_down == at_the_start);
  up(app, mouse);
  down(app, mouse, from);
  up(app, mouse);
  check(tile_clicks == 1);
}

// A drag is an item of crui::first, with a handler that takes the speed or nothing.
void a_drag_is_an_item_of_first(crui::application& app, crui::pointer<>& mouse, crui::obj grid, crui::obj tile) {
  const crui::point from = middle(tile);
  const auto one = [&](crui::task<> task) {
    reset();
    first_result = 0;
    auto holder = owner();
    check(crui::spawn(std::move(task), holder));
    down(app, mouse, from);
    for (int i = 1; i <= 4; ++i) move(app, mouse, {from.x + 10 * i, from.y});
    up(app, mouse);
    lv_obj_delete(holder.raw());
  };
  one(drag_or_time(grid));
  check(first_result == 1);
  one(drag_or_time_plain(grid));
  check(first_result == 4);
}

// A drag takes its state from an animation of it: the animation's wait ends with false, and the state goes
// on from where it stands, with the finger.
int animation_result = -1;
crui::task<> settle(int to) { animation_result = co_await crui::animate(pan, to * px, 1000 * ms) ? 1 : 0; }

void a_drag_takes_its_state_from_an_animation(crui::application& app, crui::pointer<>& mouse, crui::obj grid, crui::obj tile) {
  reset();
  animation_result = -1;
  auto holder = owner();
  check(crui::spawn(follow_sideways(grid), holder));
  check(crui::spawn(settle(pan_last), holder));
  const crui::point from = middle(tile);
  down(app, mouse, from);
  move(app, mouse, {from.x + 5, from.y});
  const int before = pan.get().raw();
  check(before > pan_start && animation_result == -1);  // a tap so far: the animation runs
  move(app, mouse, {from.x + 20, from.y});
  read(app);
  const int taken_at = pan.get().raw();
  check(taken_at > before - 20);  // the finger took 20 off where the state stood
  read(app);
  read(app);
  check(animation_result == 0 && pan.get().raw() == taken_at);  // the animation's wait ended, and nothing else moves the state
  move(app, mouse, {from.x + 30, from.y});
  check(pan.get().raw() == taken_at - 10);
  up(app, mouse);
  check(drags == 1);
  lv_obj_delete(holder.raw());
}

// The widget may go while it is dragged, by the hand of something that follows the dragged state: the task
// ends, and the pointer goes on working.
constinit lv_obj_t* goes_at_50 = nullptr;
void delete_at_50(crui::length now) {
  if (now.raw() > pan_start - 50 || goes_at_50 == nullptr) return;
  lv_obj_delete(std::exchange(goes_at_50, nullptr));
}

void the_widget_may_go_while_it_is_dragged(crui::application& app, crui::pointer<>& mouse, crui::obj page, crui::obj tile) {
  reset();
  auto board = page.add<"obj">();
  lv_obj_set_size(board.raw(), 320, 100);
  lv_obj_set_pos(board.raw(), 0, 130);
  auto piece = board.add<"button">();
  read(app);
  check(crui::spawn(follow_the_finger(board), board));
  crui::effect watch{&delete_at_50, pan};
  check(watch.start());
  goes_at_50 = board.raw();
  const crui::point from = middle(piece);
  down(app, mouse, from);
  for (int i = 1; i <= 8; ++i) move(app, mouse, {from.x + 10 * i, from.y});
  up(app, mouse);
  check(goes_at_50 == nullptr && drags == 0 && pan.get() == (pan_start - 50) * px);
  down(app, mouse, middle(tile));
  up(app, mouse);
  check(tile_clicks == 1);
}

// A wait that ends with its widget, or before any press, leaves nothing in LVGL's heap.
std::size_t used() {
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  return m.total_size - m.free_size;
}

void nothing_is_left(crui::application& app, crui::pointer<>& mouse, crui::obj page) {
  const auto round = [&] {
    auto owner = page.add<"obj">();
    lv_obj_set_size(owner.raw(), 100, 60);
    lv_obj_set_pos(owner.raw(), 0, 130);
    read(app);
    check(crui::spawn(follow_the_finger(owner), owner));
    const crui::point from = middle(owner);
    down(app, mouse, from);
    move(app, mouse, {from.x + 20, from.y});  // dragged, and deleted under the finger
    read(app);
    lv_obj_delete(owner.raw());
    up(app, mouse);
    owner = page.add<"obj">();
    lv_obj_set_size(owner.raw(), 100, 60);
    lv_obj_set_pos(owner.raw(), 0, 130);
    read(app);
    check(crui::spawn(follow_the_finger(owner), owner));
    down(app, mouse, middle(owner));
    move(app, mouse, {from.x + 20, from.y});
    up(app, mouse);  // a whole drag: what holds back the click takes itself off at the next press
    down(app, mouse, {300, 230});
    up(app, mouse);
    lv_obj_delete(owner.raw());
    read(app);
  };
  round();  // the first rounds may allocate or free what LVGL keeps
  round();
  const std::size_t before = used();
  round();
  check(used() == before);
}

// What breaks a precondition: a drag that moves nothing, limits out of order, a limit that is no way.
int violation(crui::obj grid, std::string_view what) {
  const int folds_not = static_cast<int>(what.size());  // the compiler cannot work the call out
  if (what == "nothing_moves") (void)crui::dragged(grid, {});
  if (what == "limits_out_of_order") (void)crui::with_finger(pan, folds_not * px, 0 * px);
  if (what == "limit_in_percent") (void)crui::dragged(grid, {.starts_after = crui::length{folds_not * pct}, .x = crui::against_finger(pan, 0 * px, 1 * px)});
  std::printf("no contract violation\n");
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  crui::pointer mouse{display};
  crui::pointer other{display};
  read(app);  // the layout: the widgets get their places
  if (argc == 2) return violation(root->get<"grid">(), argv[1]);

  const crui::obj grid = root->get<"grid">();
  const crui::obj tile = root->get<"tile">();
  a_drag_moves_its_states(app, mouse, grid, tile);
  a_tap_stays_a_tap(app, mouse, grid, tile);
  a_state_stays_between_its_limits(app, mouse, grid, tile);
  a_direction_with_no_state_drags_nothing(app, mouse, grid, tile);
  the_wait_gives_the_speed(app, mouse, grid, tile);
  only_a_press_on_the_widget_drags(app, mouse, grid, root->get<"scroller">(), root->get<"tall">());
  the_limit_is_the_waits(app, mouse, grid, tile);
  a_lost_press_ends_the_drag(app, mouse, grid, tile);
  the_pressed_widget_may_go_while_it_is_dragged(app, mouse, grid, tile);
  every_wait_over_the_press_follows(app, mouse, root->get<"page">(), grid, tile);
  a_drag_is_no_single_click(app, mouse, grid, tile);
  a_wait_that_ends_in_a_drag_leaves_no_click(app, mouse, grid, tile);
  a_second_pointer_is_not_the_drag(app, mouse, other, grid, tile);
  a_drag_is_no_swipe(app, mouse, root->get<"page">(), grid, tile);
  a_percentage_goes_through_zero(app, mouse, grid, tile);
  a_state_of_the_task_may_end_the_task(app, mouse, grid, tile);
  a_drag_is_an_item_of_first(app, mouse, grid, tile);
  a_drag_takes_its_state_from_an_animation(app, mouse, grid, tile);
  the_widget_may_go_while_it_is_dragged(app, mouse, root->get<"page">(), tile);
  nothing_is_left(app, mouse, root->get<"page">());

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
