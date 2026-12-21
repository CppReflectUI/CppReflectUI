// crui::animate(state, to, time): an animation moves a state, and what follows the state
// follows the move.
#include <crui/crui.hpp>

#include "check.hpp"

#include <mp-units/systems/si.h>

#include <algorithm>
#include <cstdint>
#include <utility>

namespace {

using namespace crui::units;
using mp_units::si::unit_symbols::g;

constinit crui::state pan{0 * px};
constinit crui::state level{crui::counter{0}};
constinit crui::state seen{crui::percent{100}};
constinit crui::state dose{10 * g};
constinit crui::frame<200, 100> frame;

constexpr auto ui = crui::group(
  {.size = {200 * px, 100 * px}},
  crui::group({.id = "dot", .size = {10 * px, 10 * px}, .x = crui::bind(pan)}),
  crui::bar({.id = "bar", .range = {0, 100}, .value = crui::bind(level)})
);

// What a task has seen of one animation.
struct outcome {
  int steps = 0;          // 1 once the wait is over
  bool finished = false;  // what co_await gave
};

// The end and the time arrive at run time: nothing here can be folded.
crui::task<> slide(int to, crui::duration time, outcome* out) {
  out->finished = co_await crui::animate(pan, to * px, time);
  out->steps    = 1;
}

void a_state_moves_to_its_end(crui::application& app, crui::display& display) {
  auto root = crui::mount<ui>(display.screen());
  if (!root) return check(false);
  outcome seen_by_task;
  const volatile int end = 100;
  crui::spawn(slide(end, 100 * ms, &seen_by_task));
  // The move starts where the state stands, and the widget that follows the state is there too.
  app.advance(50 * ms);
  app.step();
  const std::int32_t midway = pan.get().raw();
  check(midway > 0 && midway < end);
  lv_obj_update_layout(display.screen().raw());  // LVGL places a widget when it next lays out
  check(root->get<"dot">().get<"x">() == midway);
  check(seen_by_task.steps == 0);
  app.advance(100 * ms);
  app.step();
  check(pan.get() == end * px);
  check(seen_by_task.steps == 1 && seen_by_task.finished);
  pan = 0 * px;
}

void a_newer_move_takes_over_from_where_the_state_stands(crui::application& app) {
  outcome first, second;
  const volatile int far = 100, back = 20;
  crui::spawn(slide(far, 100 * ms, &first));
  app.advance(50 * ms);
  app.step();
  const std::int32_t midway = pan.get().raw();
  crui::spawn(slide(back, 100 * ms, &second));
  check(pan.get().raw() == midway);  // no jump: the newer one starts here
  app.advance(10 * ms);
  app.step();
  check(first.steps == 1 && !first.finished);  // the older wait ended, and says it was stopped
  app.advance(200 * ms);
  app.step();
  check(pan.get() == back * px);
  check(second.steps == 1 && second.finished);
  pan = 0 * px;
}

crui::task<> others(crui::duration time, outcome* out) {
  const volatile int to = 80;
  co_await crui::animate(level, crui::counter{to}, time);
  co_await crui::animate(seen, crui::percent{to / 2}, time);
  out->finished = co_await crui::animate(dose, 18 * g, time);
  out->steps    = 1;
}

void every_state_of_one_number_moves(crui::display& display) {
  auto root = crui::mount<ui>(display.screen());
  if (!root) return check(false);
  outcome seen_by_task;
  // No time: each state has its end at once, and the task never waits.
  crui::spawn(others(0 * ms, &seen_by_task));
  check(seen_by_task.steps == 1 && seen_by_task.finished);
  check(level.get() == crui::counter{80});
  check(root->get<"bar">().get<"value">() == 80);
  check(seen.get().value == 40);
  check(dose.get() == 18 * g);
  level = crui::counter{0};
}

// An animation made before the state changed moves from where the state stands when the task
// waits for it: no jump back to where it stood.
crui::task<> late(outcome* out) {
  const volatile int to = 100, first = 50;
  auto move = crui::animate(pan, to * px, 100 * ms);
  pan = first * px;
  out->finished = co_await std::move(move);
  out->steps    = 1;
}

void a_move_starts_where_the_state_stands_when_it_is_awaited(crui::application& app) {
  outcome seen_by_task;
  crui::spawn(late(&seen_by_task));
  check(pan.get() == 50 * px);
  app.advance(50 * ms);
  app.step();
  check(pan.get().raw() >= 50 && pan.get().raw() < 100);
  app.advance(100 * ms);
  app.step();
  check(pan.get() == 100 * px);
  check(seen_by_task.steps == 1 && seen_by_task.finished);
  pan = 0 * px;
}

// A wait for the state's change beside an animation of it that takes no time: arming the
// animation sets the state, which ends the other wait while both are still being armed.
crui::task<> races(outcome* out) {
  const volatile int to = 60;
  const std::size_t winner = co_await crui::first(crui::changed(pan), crui::animate(pan, to * px, 0 * ms));
  out->finished = winner == 0;
  out->steps    = 1;
}

void a_move_of_no_time_may_end_another_wait_of_its_task() {
  outcome seen_by_task;
  crui::spawn(races(&seen_by_task));
  check(pan.get() == 60 * px);
  check(seen_by_task.steps == 1 && seen_by_task.finished);  // the change was first, and the task went on once
  check(lv_anim_count_running() == 0);
  pan = 0 * px;
}

// How far a curve goes decides how long its way may be: LVGL multiplies the two in 32 bits.
static_assert(crui::detail::reach_of(crui::bezier{0.25, 0.1, 0.25, 1}) == 2);
static_assert(crui::detail::reach_of(crui::bezier{0.5, 4, 0.5, 4}) == 4);
static_assert(crui::detail::reach_of(crui::bezier{0.5, -10, 0.5, 2}) == 9);
static_assert(crui::detail::reach_of(crui::bezier{0.5, 3, 0.5, 1}) == 4);  // 2.25, rounded up, and 1
static_assert(crui::detail::way_fits(crui::detail::longest_way, 2) && !crui::detail::way_fits(crui::detail::longest_way + 1, 2));
static_assert(crui::detail::way_fits(-crui::detail::longest_way, 1) && !crui::detail::way_fits(-crui::detail::longest_way - 1, 2));
static_assert(crui::detail::way_fits(crui::detail::longest_way / 2, 4) && !crui::detail::way_fits(crui::detail::longest_way / 2 + 1, 4));
static_assert(crui::detail::stays_between(crui::bezier{0.3, 0, 0.6, 1}) && !crui::detail::stays_between(crui::bezier{0.3, -0.1, 0.6, 1}));
static_assert(!crui::detail::stays_between(crui::bezier{0.3, 0, 0.6, 1.1}) && !crui::detail::stays_between(crui::bezier{0.3, 1.1, 0.6, 1}));
static_assert(!crui::detail::stays_between(crui::bezier{0.3, 0.5, 0.6, -0.1}));
static_assert(crui::detail::ends_fit(0, 100, 2) && crui::detail::ends_fit(INT32_MAX - 200, INT32_MAX - 100, 2));
static_assert(!crui::detail::ends_fit(INT32_MAX - 200, INT32_MAX - 100, 3));
static_assert(!crui::detail::ends_fit(INT32_MIN + 200, INT32_MIN + 100, 3) && crui::detail::ends_fit(INT32_MIN + 200, INT32_MIN + 100, 2));

crui::task<> springs(int to, outcome* out) {
  out->finished = co_await crui::animate(level, crui::counter{to}, 100 * ms, crui::bezier{0.3, 3, 0.6, 3});
  out->steps    = 1;
}

// A curve that goes past its end takes the state past it and brings it back to the end.
void a_curve_may_take_a_state_past_its_end(crui::application& app) {
  outcome seen_by_task;
  const volatile int end = 1000;
  level = crui::counter{0};
  crui::spawn(springs(end, &seen_by_task));
  int highest = 0;
  for (int step = 0; step < 12 && seen_by_task.steps == 0; ++step) {
    app.advance(10 * ms);
    app.step();
    highest = std::max(highest, level.get().value);
  }
  check(highest > end && highest < 3 * end);
  check(seen_by_task.steps == 1 && seen_by_task.finished && level.get().value == end);
  level = crui::counter{0};
}

// A path that stays between its ends may run next to the largest number.
void a_plain_move_may_run_next_to_the_largest_number(crui::application& app) {
  outcome seen_by_task;
  level = crui::counter{INT32_MAX - 100};
  crui::spawn([](outcome* out) -> crui::task<> {
    out->finished = co_await crui::animate(level, crui::counter{INT32_MAX}, 50 * ms);
    out->steps    = 1;
  }(&seen_by_task));
  app.advance(100 * ms);
  app.step();
  check(seen_by_task.finished && level.get().value == INT32_MAX);
  level = crui::counter{0};
}

void a_task_that_ends_leaves_the_state_where_it_stands(crui::application& app, crui::display& display) {
  outcome seen_by_task;
  const volatile int end = 100;
  // The task belongs to a widget, and ends with it in the middle of the move.
  auto owner = display.screen().add<"obj">();
  crui::spawn(slide(end, 100 * ms, &seen_by_task), owner);
  app.advance(50 * ms);
  app.step();
  lv_obj_delete(owner.raw());
  const std::int32_t stopped_at = pan.get().raw();
  check(stopped_at > 0 && stopped_at < end);
  check(lv_anim_count_running() == 0);
  app.advance(200 * ms);
  app.step();
  check(pan.get().raw() == stopped_at);
  check(seen_by_task.steps == 0);
  pan = 0 * px;
}

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  a_state_moves_to_its_end(app, display);
  a_newer_move_takes_over_from_where_the_state_stands(app);
  every_state_of_one_number_moves(display);
  a_move_starts_where_the_state_stands_when_it_is_awaited(app);
  a_move_of_no_time_may_end_another_wait_of_its_task();
  a_curve_may_take_a_state_past_its_end(app);
  a_plain_move_may_run_next_to_the_largest_number(app);
  a_task_that_ends_leaves_the_state_where_it_stands(app, display);
  return failures == 0 ? 0 : 1;
}
