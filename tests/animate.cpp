#include <crui/crui.hpp>

#include "check.hpp"

#include <concepts>
#include <cstdint>
#include <meta>

namespace {

using namespace crui::units;

std::size_t free_bytes() {
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  return m.free_size;
}

void click(crui::obj o) { lv_obj_send_event(o.raw(), LV_EVENT_CLICKED, nullptr); }

// Sets a flag when it is destroyed: shows that a cancelled task cleans up.
struct at_exit {
  bool* flag;
  ~at_exit() { *flag = true; }
};

// What a task has seen of one animation.
struct outcome {
  int steps = 0;         // 1 once the wait is over
  bool finished = false; // what co_await gave
  bool ended = false;    // the task's frame is gone
};

std::int32_t value_of(crui::view<"arc"> arc) { return arc.get<"value">(); }

// The ends and the time arrive at run time: nothing here can be folded.
crui::task<> sweep(crui::view<"arc"> arc, int from, int to, crui::duration time, outcome* out) {
  at_exit cleanup{&out->ended};
  out->finished = co_await crui::animate(arc, {.value = {from, to}}, time);
  out->steps = 1;
}

void an_animation_runs_to_its_end(crui::obj screen) {
  auto arc = screen.add<"arc">();
  const auto before = free_bytes();
  outcome out;
  check(crui::spawn(sweep(arc, 10, 90, 300 * ms, &out)));
  check(value_of(arc) == 10);  // the start value is set at once
  check(out.steps == 0 && lv_anim_count_running() == 1);

  lv_test_wait(150);
  check(value_of(arc) > 10 && value_of(arc) < 90);
  check(out.steps == 0);

  lv_test_wait(200);
  check(value_of(arc) == 90);
  check(out.steps == 1 && out.finished && out.ended);
  check(lv_anim_count_running() == 0);
  check(free_bytes() == before);  // no animation, timer or frame is left

  // It can run downwards, and with no time at all.
  outcome down;
  check(crui::spawn(sweep(arc, 80, 20, 100 * ms, &down)));
  lv_test_wait(50);
  check(value_of(arc) < 80 && value_of(arc) > 20);
  lv_test_wait(100);
  check(value_of(arc) == 20 && down.finished);

  outcome instant;
  check(crui::spawn(sweep(arc, 0, 55, 0 * ms, &instant)));
  check(value_of(arc) == 55 && instant.finished && instant.ended);  // at once

  // With no time, it still takes the property over from an animation that runs.
  outcome slow, jump;
  check(crui::spawn(sweep(arc, 0, 100, 200 * ms, &slow)));
  lv_test_wait(50);
  check(crui::spawn(sweep(arc, 0, 70, 0 * ms, &jump)));
  check(jump.finished && lv_anim_count_running() == 0);
  lv_test_wait(1);
  check(slow.steps == 1 && !slow.finished);
  lv_test_wait(200);
  check(value_of(arc) == 70);
  check(free_bytes() == before);
  lv_obj_delete(arc.raw());
}

// Lengths, in pixels and in percent of the parent, and an angle.
crui::task<> resize(crui::obj box, int from, int to, bool* done) {
  co_await crui::animate(box, {.width = {from * px, to * px}}, 100 * ms);
  co_await crui::animate(box, {.height = {from * pct, to * pct}}, 100 * ms);
  co_await crui::animate(box, {.y = {-from * pct, -to * pct}}, 100 * ms);
  *done = true;
}

crui::task<> turn(crui::view<"arc"> arc, int from, int to, bool* done) {
  co_await crui::animate(arc, {.rotation = {from * deg, to * deg}}, 100 * ms);
  *done = true;
}

// An easing curve as LVGL counts it, and which curves it can follow.
static_assert(crui::detail::bezier_part(0) == 0 && crui::detail::bezier_part(1) == 1024);
static_assert(crui::detail::bezier_part(0.5) == 512 && crui::detail::bezier_part(-0.25) == -256);
static_assert(crui::detail::bezier_part(0.33) == 338 && crui::detail::bezier_part(-0.33) == -338);
static_assert(crui::detail::bezier_part(0.7) == 717 && crui::detail::bezier_part(-0.7) == -717);  // rounded, not cut
// A y is whatever LVGL's 16 bits hold: -32 to just under 32.
static_assert(crui::detail::fits_bezier(0) && crui::detail::fits_bezier(-32) && crui::detail::fits_bezier(31.999));
static_assert(!crui::detail::fits_bezier(-32.001) && !crui::detail::fits_bezier(32));
static_assert(!crui::detail::fits_bezier(31.9999));  // rounds to 32768, one more than 16 bits hold
static_assert(crui::detail::usable(crui::bezier{}) && crui::detail::usable(crui::bezier{0, 0, 1, 1}));
static_assert(crui::detail::usable(crui::bezier{0.3, -32, 0.7, 31.999}));
static_assert(crui::detail::usable(crui::bezier{0, 0, 0, 1}) && crui::detail::usable(crui::bezier{1, 0, 1, 1}));  // x at its ends
static_assert(crui::detail::usable(crui::bezier{0.3, 31.999, 0.7, -32}));  // either y may overshoot either way
static_assert(!crui::detail::usable(crui::bezier{-0.1, 0, 1, 1}) && !crui::detail::usable(crui::bezier{1.1, 0, 1, 1}));
static_assert(!crui::detail::usable(crui::bezier{0, 0, -0.1, 1}) && !crui::detail::usable(crui::bezier{0, 0, 1.1, 1}));
static_assert(!crui::detail::usable(crui::bezier{0, -33, 1, 1}) && !crui::detail::usable(crui::bezier{0, 33, 1, 1}));
static_assert(!crui::detail::usable(crui::bezier{0, 0, 1, -33}) && !crui::detail::usable(crui::bezier{0, 0, 1, 33}));

// What an easing is: one speed, a curve, or one of LVGL's paths.
static_assert(!crui::easing{}.is_curve() && !crui::ease::linear.is_curve());
static_assert(!crui::easing{crui::bezier{}}.is_curve());  // a straight line is one speed
constexpr crui::easing fall{crui::bezier{0.33, 0, 0.67, 0.33}};
static_assert(fall.is_curve() && fall.curve() == crui::bezier{0.33, 0, 0.67, 0.33});
static_assert(!crui::ease::in.is_curve() && !crui::ease::in_out.is_curve() && !crui::ease::bounce.is_curve());

// The path LVGL is given. Checked at run time: with -fsanitize=undefined GCC does not
// compare the addresses of two functions in a constant expression.
void easings_name_lvgl_paths() {
  check(crui::easing{}.path() == &lv_anim_path_linear && crui::ease::linear.path() == &lv_anim_path_linear);
  check(crui::easing{crui::bezier{}}.path() == &lv_anim_path_linear);
  check(fall.path() == &lv_anim_path_custom_bezier3);
  check(crui::ease::in_quad.path() == &lv_anim_path_custom_bezier3);
  check(crui::ease::in.path() == &lv_anim_path_ease_in && crui::ease::out.path() == &lv_anim_path_ease_out);
  check(crui::ease::in_out.path() == &lv_anim_path_ease_in_out);
  check(crui::ease::overshoot.path() == &lv_anim_path_overshoot);
  check(crui::ease::bounce.path() == &lv_anim_path_bounce && crui::ease::step.path() == &lv_anim_path_step);
}

// Every animation path LVGL has is named in crui::ease. A new one in LVGL fails here.
consteval std::size_t lvgl_paths() {
  std::size_t n = 0;
  for (auto f : crui::detail::api_table<>)
    if (std::meta::identifier_of(f).starts_with("lv_anim_path_")) ++n;
  return n;
}
// linear, in, out, in_out, overshoot, bounce and step, and the one behind every curve.
static_assert(lvgl_paths() == 8);

// A named curve has the numbers LVGL gives it.
constexpr bool has_parts(const crui::easing& e, int x1, int y1, int x2, int y2) {
  const auto& c = e.curve();
  return e.is_curve() && crui::detail::bezier_part(c.x1) == x1 && crui::detail::bezier_part(c.y1) == y1 &&
         crui::detail::bezier_part(c.x2) == x2 && crui::detail::bezier_part(c.y2) == y2;
}
static_assert(has_parts(crui::ease::in_sine, LV_BEZIER_VAL_FLOAT(0.12), 0, LV_BEZIER_VAL_FLOAT(0.39), 0));
static_assert(has_parts(crui::ease::out_quad, LV_BEZIER_VAL_FLOAT(0.5), 1024, LV_BEZIER_VAL_FLOAT(0.89), 1024));
static_assert(has_parts(crui::ease::in_out_cubic, LV_BEZIER_VAL_FLOAT(0.65), 0, LV_BEZIER_VAL_FLOAT(0.35), 1024));
static_assert(has_parts(crui::ease::in_circ, LV_BEZIER_VAL_FLOAT(0.55), 0, 1024, LV_BEZIER_VAL_FLOAT(0.45)));
static_assert(has_parts(crui::ease::in_back, LV_BEZIER_VAL_FLOAT(0.36), 0, LV_BEZIER_VAL_FLOAT(0.66),
                        LV_BEZIER_VAL_FLOAT(-0.56)));
static_assert(has_parts(crui::ease::out_back, LV_BEZIER_VAL_FLOAT(0.34), LV_BEZIER_VAL_FLOAT(1.56),
                        LV_BEZIER_VAL_FLOAT(0.64), 1024));
// Each of the 24 named curves is a curve that LVGL can follow.
constexpr const crui::easing* named[] = {
    &crui::ease::in_sine,  &crui::ease::out_sine,  &crui::ease::in_out_sine,  &crui::ease::in_quad,
    &crui::ease::out_quad, &crui::ease::in_out_quad, &crui::ease::in_cubic,   &crui::ease::out_cubic,
    &crui::ease::in_out_cubic, &crui::ease::in_quart, &crui::ease::out_quart, &crui::ease::in_out_quart,
    &crui::ease::in_quint, &crui::ease::out_quint, &crui::ease::in_out_quint, &crui::ease::in_expo,
    &crui::ease::out_expo, &crui::ease::in_out_expo, &crui::ease::in_circ,    &crui::ease::out_circ,
    &crui::ease::in_out_circ, &crui::ease::in_back, &crui::ease::out_back,    &crui::ease::in_out_back};
constexpr bool all_usable() {
  for (const crui::easing* e : named)
    if (!e->is_curve() || !crui::detail::usable(e->curve())) return false;
  return true;
}
static_assert(all_usable());

crui::task<> eased(crui::view<"arc"> arc, crui::easing how, outcome* out) {
  out->finished = co_await crui::animate(arc, {.value = {0, 1000}}, 400 * ms, how);
  out->steps = 1;
}

// The value half way through an animation from 0 to 1000 with this easing. The
// easing changes how the value moves, never where it ends.
std::int32_t half_way(crui::view<"arc"> arc, crui::easing how) {
  outcome out;
  check(crui::spawn(eased(arc, how, &out)));
  lv_test_wait(200);
  const std::int32_t middle = value_of(arc);
  check(out.steps == 0);
  lv_test_wait(250);
  check(value_of(arc) == 1000 && out.steps == 1 && out.finished);
  return middle;
}

void an_easing_shapes_the_motion(crui::obj screen) {
  auto arc = screen.add<"arc">();
  arc.set({.range = {0, 1000}});
  const auto before = free_bytes();

  const auto straight = half_way(arc, {});
  check(straight > 440 && straight < 560);
  check(half_way(arc, crui::ease::linear) == straight);

  // A curve. Like a fall under gravity: slow first. This one is the parabola t * t.
  const auto falling = half_way(arc, crui::bezier{0.33, 0, 0.67, 0.33});
  check(falling > 180 && falling < 330);
  // Like a rise: fast first.
  const auto rising = half_way(arc, crui::bezier{0.33, 0.67, 0.67, 1});
  check(rising > 670 && rising < 820);
  // A design token of an easing curve is given as it is.
  const crui::token<crui::bezier> from_tokens{crui::bezier{0.33, 0, 0.67, 0.33}, crui::detail::from_design_tokens{}};
  check(half_way(arc, from_tokens) == falling);

  // LVGL's paths and named curves.
  check(half_way(arc, crui::ease::in) < 400);
  check(half_way(arc, crui::ease::out) > 600);
  const auto both = half_way(arc, crui::ease::in_out);
  check(both > 400 && both < 600);
  check(half_way(arc, crui::ease::in_quad) < 400);
  check(half_way(arc, crui::ease::out_quad) > 600);
  check(half_way(arc, crui::ease::in_expo) < 150);
  check(half_way(arc, crui::ease::overshoot) > 500);
  check(half_way(arc, crui::ease::step) == 0);  // nothing until the end
  const auto bouncing = half_way(arc, crui::ease::bounce);
  check(bouncing > 500 && bouncing <= 1000);

  check(lv_anim_count_running() == 0 && free_bytes() == before);
  lv_obj_delete(arc.raw());
}

// An angle in tenths of a degree is animated in tenths: an image's rotation.
static_assert(requires { crui::animatable<"image">{}.rotation; });
crui::task<> turn(crui::view<"image"> image, outcome* out) {
  out->finished = co_await crui::animate(image, {.rotation = {0 * deg, 22.5 * deg}}, 200 * ms);
  out->steps = 1;
}
void an_image_turns_in_tenths_of_a_degree(crui::obj screen) {
  auto image = screen.add<"image">();
  // LVGL gives a widget its extra attributes at the first rotation, and keeps them.
  image.set({.rotation = 1 * deg});
  const auto before = free_bytes();
  outcome out;
  check(crui::spawn(turn(image, &out)));
  lv_test_wait(100);
  const auto half = lv_image_get_rotation(image.raw());
  check(half > 60 && half < 165);  // on its way, in tenths
  lv_test_wait(150);
  check(lv_image_get_rotation(image.raw()) == 225 && out.steps == 1 && out.finished);
  check(image.get<"rotation">() == 22.5 * deg);
  check(free_bytes() == before);
  lv_obj_delete(image.raw());
}

void every_kind_of_number_is_animated(crui::obj screen) {
  auto parent = screen.add<"obj">();
  parent.set({.height = 200 * px, .width = 300 * px});
  auto box = parent.add<"obj">();
  bool done = false;
  check(crui::spawn(resize(box, 20, 60, &done)));
  lv_test_wait(50);
  check(lv_obj_get_width(box.raw()) > 20 && lv_obj_get_width(box.raw()) < 60);
  lv_test_wait(100);
  check(lv_obj_get_width(box.raw()) == 60);  // the first is over, the second runs
  lv_test_wait(110);
  const auto content_height = lv_obj_get_content_height(parent.raw());
  check(lv_obj_get_height(box.raw()) == content_height * 60 / 100);
  check(!done);
  lv_test_wait(110);
  check(done);
  check(lv_obj_get_y_aligned(box.raw()) == LV_PCT(-60));

  auto arc = screen.add<"arc">();
  bool turned = false;
  check(crui::spawn(turn(arc, 0, 270, &turned)));
  lv_test_wait(50);
  check(lv_arc_get_rotation(arc.raw()) > 0 && lv_arc_get_rotation(arc.raw()) < 270);
  lv_test_wait(100);
  check(turned && lv_arc_get_rotation(arc.raw()) == 270);

  lv_obj_delete(parent.raw());
  lv_obj_delete(arc.raw());
}

// The checks behind the two ends, with values the compiler cannot fold.
void ends_are_checked(int a, int b) {
  using crui::detail::can_run_between;
  using crui::detail::length_scale;
  using crui::detail::scale_of;
  check(scale_of(a * px) == length_scale::pixels);
  check(scale_of(-a * px) == length_scale::pixels);
  check(scale_of(a * pct) == length_scale::percent);
  check(scale_of(-a * pct) == length_scale::negative_percent);
  check(scale_of(crui::size_content) == length_scale::content);

  check(can_run_between(a * px, b * px));
  check(can_run_between(a * px, -b * px));
  check(can_run_between(crui::length{a * pct}, crui::length{b * pct}));
  check(can_run_between(crui::length{-a * pct}, crui::length{-b * pct}));
  check(!can_run_between(a * px, b * pct));
  check(!can_run_between(crui::length{a * pct}, crui::length{-b * pct}));
  check(!can_run_between(crui::size_content, crui::size_content));
  check(can_run_between(crui::horizontal{a * px}, crui::horizontal{b * px}));
  check(!can_run_between(crui::vertical{a * px}, crui::vertical{b * pct}));
  check(can_run_between(a * deg, b * deg));
  check(can_run_between(crui::opa{a * pct}, crui::opa{b * pct}));

  const std::uint32_t large = 0x80000000u + static_cast<std::uint32_t>(a);
  check(can_run_between(crui::strict<std::uint32_t>{static_cast<std::uint32_t>(a)},
                        crui::strict<std::uint32_t>{static_cast<std::uint32_t>(b)}));
  check(!can_run_between(crui::strict<std::uint32_t>{large}, crui::strict<std::uint32_t>{0u}));
  check(!can_run_between(crui::strict<std::uint32_t>{0u}, crui::strict<std::uint32_t>{large}));

  const crui::from_to<crui::angle> unset;
  const crui::from_to<crui::angle> set{a * deg, b * deg};
  check(!unset.is_set() && set.is_set());
  check(set.from() == a * deg && set.to() == b * deg);

  crui::animatable<"arc"> what{};
  check(crui::detail::count_set<"arc">(what) == 0);
  what.value = {a, b};
  check(crui::detail::count_set<"arc">(what) == 1);
  what.rotation = {a * deg, b * deg};
  check(crui::detail::count_set<"arc">(what) == 2);
}

// Whichever comes first decides; the animation that loses is deleted.
crui::task<> sweep_or_timeout(crui::view<"arc"> arc, crui::duration limit, int* answer, bool* ended) {
  at_exit cleanup{ended};
  *answer = co_await crui::first(
      crui::animate(arc, {.value = {0, 100}}, 200 * ms).then([](bool finished) {
        return finished ? 1 : -1;
      }),
      crui::sleep(limit).then([] { return 2; }));
}

// Without handlers, crui::first says which one won.
crui::task<> sweep_or_click(crui::view<"arc"> arc, crui::view<"button"> button, std::size_t* which) {
  *which = co_await crui::first(crui::animate(arc, {.value = {0, 100}}, 200 * ms),
                              button.next().clicked);
}

// A handler that does not look at how the animation ended.
crui::task<> sweep_then_count(crui::view<"arc"> arc, int* count) {
  co_await crui::first(crui::animate(arc, {.value = {0, 100}}, 50 * ms).then([&] { ++*count; }));
}

void first_of_several(crui::obj screen) {
  auto arc = screen.add<"arc">();
  auto button = screen.add<"button">();
  const auto before = free_bytes();

  int answer = 0;
  bool ended = false;
  check(crui::spawn(sweep_or_timeout(arc, 500 * ms, &answer, &ended)));
  lv_test_wait(250);
  check(answer == 1 && ended && value_of(arc) == 100);
  lv_test_wait(400);  // the sleep that lost does not come back
  check(answer == 1);

  answer = 0;
  ended = false;
  check(crui::spawn(sweep_or_timeout(arc, 100 * ms, &answer, &ended)));
  lv_test_wait(120);
  check(answer == 2 && ended);
  check(lv_anim_count_running() == 0);  // the animation that lost is deleted
  const auto stopped_at = value_of(arc);
  check(stopped_at > 0 && stopped_at < 100);
  lv_test_wait(200);
  check(value_of(arc) == stopped_at);  // and the property stays where it was

  std::size_t which = 99;
  check(crui::spawn(sweep_or_click(arc, button, &which)));
  lv_test_wait(100);
  click(button);
  check(which == 1 && lv_anim_count_running() == 0);
  check(crui::spawn(sweep_or_click(arc, button, &which)));
  lv_test_wait(250);
  check(which == 0);

  int count = 0;
  check(crui::spawn(sweep_then_count(arc, &count)));
  lv_test_wait(80);
  check(count == 1);

  check(free_bytes() == before);
  lv_obj_delete(arc.raw());
  lv_obj_delete(button.raw());
}

// Deleting the widget ends the task, while it waits for the animation and later.
crui::task<> sweep_then_sleep(crui::view<"arc"> arc, outcome* out) {
  at_exit cleanup{&out->ended};
  out->finished = co_await crui::animate(arc, {.value = {0, 100}}, 100 * ms);
  out->steps = 1;
  co_await crui::sleep(60000 * ms);
  out->steps = 2;
}

// A task that waits for a click on one widget and then animates another.
crui::task<> click_then_sweep(crui::view<"button"> button, crui::view<"arc"> arc, outcome* out) {
  at_exit cleanup{&out->ended};
  co_await button.next().clicked;
  out->finished = co_await crui::animate(arc, {.value = {0, 100}}, 100 * ms);
  out->steps = 1;
}

// A task that deletes the widget and then asks for an animation of it.
crui::task<> deletes_then_sweeps(crui::view<"arc"> arc, outcome* out) {
  at_exit cleanup{&out->ended};
  co_await arc.next().clicked;
  lv_obj_delete(arc.raw());
  out->steps = 1;
  out->finished = co_await crui::animate(arc, {.value = {0, 100}}, 100 * ms);  // must not touch it
  out->steps = 2;
}

// A task that wants to see the deletion waits for it.
crui::task<> sweep_or_gone(crui::view<"arc"> arc, int* answer) {
  *answer = co_await crui::first(crui::animate(arc, {.value = {0, 100}}, 100 * ms).then([] {
                                 return 1;
                               }),
                               arc.next().gone.then([] { return 2; }));
}

void cancelling_deletes_the_animation(crui::obj screen) {
  const auto before = free_bytes();
  {
    // The widget is deleted in the middle of its animation.
    auto arc = screen.add<"arc">();
    outcome out;
    check(crui::spawn(sweep_then_sleep(arc, &out)));
    lv_test_wait(50);
    check(lv_anim_count_running() == 1 && !out.ended);
    lv_obj_delete(arc.raw());
    check(out.ended && out.steps == 0);
    check(lv_anim_count_running() == 0);
    lv_test_wait(200);
    check(out.steps == 0);  // nothing of the ended task ran later
  }
  {
    // The widget is deleted after its animation: the task is still tied to it.
    auto arc = screen.add<"arc">();
    outcome out;
    check(crui::spawn(sweep_then_sleep(arc, &out)));
    lv_test_wait(150);
    check(out.steps == 1 && out.finished && !out.ended);
    lv_obj_delete(arc.raw());
    check(out.ended && out.steps == 1);
  }
  {
    // Another widget the task has waited on is deleted: the animation goes too.
    auto button = screen.add<"button">();
    auto arc = screen.add<"arc">();
    outcome out;
    check(crui::spawn(click_then_sweep(button, arc, &out)));
    click(button);
    lv_test_wait(50);
    check(lv_anim_count_running() == 1);
    lv_obj_delete(button.raw());
    check(out.ended && out.steps == 0 && lv_anim_count_running() == 0);
    const auto stopped_at = value_of(arc);
    lv_test_wait(100);
    check(value_of(arc) == stopped_at);
    lv_obj_delete(arc.raw());
  }
  {
    auto arc = screen.add<"arc">();
    outcome out;
    check(crui::spawn(deletes_then_sweeps(arc, &out)));
    click(arc);
    check(out.steps == 1 && out.ended);
    check(lv_anim_count_running() == 0);
  }
  {
    auto arc = screen.add<"arc">();
    int answer = 0;
    check(crui::spawn(sweep_or_gone(arc, &answer)));
    lv_test_wait(50);
    lv_obj_delete(arc.raw());
    check(answer == 2 && lv_anim_count_running() == 0);
  }
  lv_test_wait(50);
  check(free_bytes() == before);
}

// Sweeps again and again, and counts how often and how the sweeps ended.
struct tally {
  int finished = 0;
  int stopped = 0;
  bool ended = false;
};
crui::task<> pulse(crui::view<"arc"> arc, int rounds, tally* out) {
  at_exit cleanup{&out->ended};
  for (int i = 0; i < rounds; ++i) {
    const bool finished = co_await crui::animate(arc, {.value = {0, 100}}, 100 * ms);
    ++(finished ? out->finished : out->stopped);
  }
}

void a_stopped_animation_ends_the_wait(crui::obj screen) {
  auto arc = screen.add<"arc">();
  const auto before = free_bytes();
  {
    // lv_anim_delete() from outside: the wait is over in the next turn, with false.
    outcome out;
    check(crui::spawn(sweep(arc, 0, 100, 200 * ms, &out)));
    lv_test_wait(50);
    check(lv_anim_delete(arc.raw(), nullptr));
    check(out.steps == 0);  // not inside lv_anim_delete
    lv_test_wait(1);
    check(out.steps == 1 && !out.finished && out.ended);
  }
  {
    // A newer animation of the same property takes over, as in LVGL.
    outcome older, newer;
    check(crui::spawn(sweep(arc, 0, 100, 200 * ms, &older)));
    lv_test_wait(50);
    check(crui::spawn(sweep(arc, 40, 60, 100 * ms, &newer)));
    check(lv_anim_count_running() == 1 && value_of(arc) == 40);
    check(older.steps == 0);
    lv_test_wait(1);
    check(older.steps == 1 && !older.finished);
    check(newer.steps == 0);
    lv_test_wait(120);
    check(newer.steps == 1 && newer.finished && value_of(arc) == 60);
  }
  {
    // Another property of the same widget is another animation: both run.
    outcome value;
    bool turned = false;
    check(crui::spawn(sweep(arc, 0, 100, 100 * ms, &value)));
    check(crui::spawn(turn(arc, 0, 90, &turned)));
    check(lv_anim_count_running() == 2);
    lv_test_wait(120);
    check(value.finished && turned);
  }
  {
    // Two tasks that keep taking the property from each other both get on.
    tally a, b;
    check(crui::spawn(pulse(arc, 3, &a)));
    lv_test_wait(30);
    check(crui::spawn(pulse(arc, 3, &b)));
    lv_test_wait(1000);
    check(a.ended && b.ended);
    check(a.finished + a.stopped == 3 && b.finished + b.stopped == 3);
    check(a.stopped > 0);
    check(lv_anim_count_running() == 0);
  }
  {
    // A stopped wait that is cancelled before its next turn leaves nothing behind.
    outcome out;
    auto other = screen.add<"arc">();
    check(crui::spawn(sweep(other, 0, 100, 200 * ms, &out)));
    lv_test_wait(50);
    check(lv_anim_delete(other.raw(), nullptr));
    lv_obj_delete(other.raw());
    check(out.ended && out.steps == 0);
    lv_test_wait(10);
    check(out.steps == 0);
  }
  check(free_bytes() == before);
  lv_obj_delete(arc.raw());
}

// The same property twice in one crui::first: the second takes over from the first,
// which is then the first to be over.
crui::task<> same_property_twice(crui::view<"arc"> arc, std::size_t* which) {
  *which = co_await crui::first(crui::animate(arc, {.value = {0, 100}}, 100 * ms),
                              crui::animate(arc, {.value = {50, 60}}, 100 * ms));
}

void the_same_property_twice_in_first(crui::obj screen) {
  auto arc = screen.add<"arc">();
  const auto before = free_bytes();
  std::size_t which = 99;
  check(crui::spawn(same_property_twice(arc, &which)));
  check(which == 99 && value_of(arc) == 50);
  lv_test_wait(1);
  check(which == 0);
  check(lv_anim_count_running() == 0);
  check(free_bytes() == before);
  lv_obj_delete(arc.raw());
}

template <class A>
concept has_range = requires(A a) { a.range; };
template <class A>
concept has_mode = requires(A a) { a.mode; };
template <class A>
concept has_text = requires(A a) { a.text; };
template <class A>
concept has_on_clicked = requires(A a) { a.on_clicked; };
template <class A>
concept has_style = requires(A a) { a.style; };

}  // namespace

int main(int argc, char**) {
  lv_init();
  lv_test_display_create(320, 240);
  auto screen = crui::screen_active();

  // The struct lists the properties that take one number, and only those.
  static_assert(std::same_as<decltype(crui::animatable<"arc">{}.value),
                             crui::from_to<crui::strict<std::int32_t>>>);
  static_assert(std::same_as<decltype(crui::animatable<"arc">{}.rotation), crui::from_to<crui::angle>>);
  static_assert(std::same_as<decltype(crui::animatable<"arc">{}.width), crui::from_to<crui::horizontal>>);
  static_assert(std::same_as<decltype(crui::animatable<"label">{}.y), crui::from_to<crui::vertical>>);
  static_assert(!has_range<crui::animatable<"arc">>);       // two values
  static_assert(!has_mode<crui::animatable<"arc">>);        // an enum
  static_assert(!has_text<crui::animatable<"label">>);      // text
  static_assert(!has_on_clicked<crui::animatable<"obj">>);  // an event
  static_assert(!has_style<crui::animatable<"obj">>);

  an_animation_runs_to_its_end(screen);
  easings_name_lvgl_paths();
  an_easing_shapes_the_motion(screen);
  an_image_turns_in_tenths_of_a_degree(screen);
  every_kind_of_number_is_animated(screen);
  ends_are_checked(argc + 4, argc + 9);
  first_of_several(screen);
  cancelling_deletes_the_animation(screen);
  a_stopped_animation_ends_the_wait(screen);
  the_same_property_twice_in_first(screen);

  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
