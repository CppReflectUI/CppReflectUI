// editor-check: skip, the test names the internals of two fingers, which the stubs do not declare
// crui::dragged with two fingers: a scale follows how far apart they are, a heading the line between them,
// and the two directions move so that what is under each finger stays under it. A crui::touch is fed finger
// by finger, one read of LVGL for each.
#include <crui/gesture.hpp>
#include <crui/crui.hpp>
#include <crui/detail/pinch.hpp>
#include <crui/pointer.hpp>
#include <crui/touch.hpp>

#include "check.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <string_view>
#include <utility>

namespace {

using namespace crui::units;
using crui::point;

int tile_clicks = 0;
void count_click() { ++tile_clicks; }

// A sheet that two fingers move, with a tile on it.
//! [page]
constexpr auto ui = crui::group(
    {.id = "page", .scroll_dir = "none", .size = {320 * px, 240 * px}},
    crui::group({.id = "sheet", .scroll_dir = "none", .size = {300 * px, 220 * px}},
                crui::button({.id = "tile", .size = {80 * px, 60 * px}, .on_clicked = &count_click})));
//! [page]

constexpr int width = 320;
constexpr int height = 240;
constexpr int full_turn = 3600;  // tenths of a degree
constinit crui::frame<width, height> frame;

//! [wait]
constexpr crui::scale smallest{64};
constexpr crui::scale largest{1024};
constexpr int far = 2000;

// How large the sheet is drawn, which way it is turned, and where its middle lies from the middle of its widget.
constinit crui::state<crui::scale> zoom{crui::scale{}};
constinit crui::state<crui::decidegrees> heading{crui::decidegrees{0}};
constinit crui::state<crui::length> across{0 * px};
constinit crui::state<crui::length> down_the_sheet{0 * px};

int drags = 0;
crui::drag_speed left_at{};
crui::task<> follow_two_fingers(crui::obj sheet) {
  left_at = co_await crui::dragged(sheet, {.scale = crui::with_pinch(zoom, smallest, largest),
                                           .turn = crui::with_twist(heading),
                                           .x = crui::with_finger(across, -far * px, far * px),
                                           .y = crui::with_finger(down_the_sheet, -far * px, far * px)});
  ++drags;
}
//! [wait]

constinit crui::state<crui::angle> whole_degrees{0 * deg};
crui::task<> follow_a_twist(crui::obj sheet) {
  co_await crui::dragged(sheet, {.turn = crui::with_twist(whole_degrees)});
  ++drags;
}

crui::task<> follow_a_pinch(crui::obj sheet) {
  co_await crui::dragged(sheet, {.scale = crui::with_pinch(zoom, smallest, largest)});
  ++drags;
}

crui::task<> move_to(crui::state<crui::length>& state, crui::length to) {
  co_await crui::animate(state, to, 400 * ms);
}

crui::task<> follow_one_finger(crui::obj sheet) {
  left_at = co_await crui::dragged(sheet, {.x = crui::with_finger(across, -far * px, far * px),
                                           .y = crui::with_finger(down_the_sheet, -far * px, far * px)});
  ++drags;
}

constexpr int read_ms = 40;

// One read of LVGL, `read_ms` after the one before.
void read(crui::application& app) {
  app.advance(read_ms * ms);
  app.step();
}

void reset() {
  tile_clicks = 0;
  drags = 0;
  left_at = {};
  zoom = crui::scale{};
  heading = crui::decidegrees{0};
  whole_degrees = 0 * deg;
  across = 0 * px;
  down_the_sheet = 0 * px;
}

// What a task of a test belongs to: a widget that no press finds.
crui::obj owner() {
  auto holder = crui::screen_active().add<"obj">();
  lv_obj_set_hidden(holder.raw(), true);
  return holder;
}

point middle(crui::obj widget) {
  lv_area_t at;
  lv_obj_get_coords(widget.raw(), &at);
  return {(at.x1 + at.x2) / 2, (at.y1 + at.y2) / 2};
}

// Where LVGL has its pointer.
point pointer_of(crui::touch<>& panel) {
  lv_point_t at;
  lv_indev_get_point(panel.raw(), &at);
  return {at.x, at.y};
}

// All fingers leave, and LVGL reads it.
void lift_all(crui::application& app, crui::touch<>& panel) {
  panel.release(0);
  panel.release(1);
  read(app);
}

// The pointer LVGL gets stays inside the display, also when the finger that is left takes it past the edge.
void the_pointer_stays_on_the_display(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_one_finger(sheet), holder));
  panel.press(0, {10, 12});
  read(app);
  panel.press(1, {300, 200});
  read(app);
  panel.release(0);
  read(app);
  panel.move(1, {250, 150});  // the pointer would be at (-40, -38)
  read(app);
  check(pointer_of(panel) == point{0, 0});
  read(app);  // the drag begins a read after the finger passed the limit
  panel.move(1, {240, 150});
  read(app);
  check(across.get() == -60 * px && down_the_sheet.get() == -50 * px);  // the drag has the finger's whole way
  lift_all(app, panel);
  check(drags == 1);
  lv_obj_delete(holder.raw());
}

// Where the sheet's own point lies on the screen: the middle of its widget, and how far the states took it.
struct exact {
  double x = 0;
  double y = 0;
};
exact own_point(crui::obj sheet) {
  lv_area_t at;
  lv_obj_get_coords(sheet.raw(), &at);
  constexpr double half = 0.5;
  return {at.x1 + lv_area_get_width(&at) * half + across.get().raw(), at.y1 + lv_area_get_height(&at) * half + down_the_sheet.get().raw()};
}

// The point of the sheet that lies under a place of the screen, in the sheet's own pixels.
exact under(crui::obj sheet, point finger) {
  constexpr double tenths_a_radian = full_turn / (2 * std::numbers::pi);
  const exact own = own_point(sheet);
  const double turn = -heading.get().tenths / tenths_a_radian;
  const double size = static_cast<double>(zoom.get().count) / LV_SCALE_NONE;
  const double x = finger.x - own.x;
  const double y = finger.y - own.y;
  return {(x * std::cos(turn) - y * std::sin(turn)) / size, (x * std::sin(turn) + y * std::cos(turn)) / size};
}

double apart(exact a, exact b) { return std::hypot(a.x - b.x, a.y - b.y); }

// The fingers go apart: the scale grows by how far apart they went, and the sheet's own point goes away from
// their middle by as much, so that what was under each finger is still under it.
void a_pinch_sizes_about_the_fingers(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_two_fingers(sheet), holder));
  const point first{100, 100};
  const point second{140, 100};
  panel.press(0, first);
  read(app);
  panel.press(1, second);
  read(app);
  const exact own_before = own_point(sheet);
  panel.seen(std::array{point{95, 100}, point{145, 100}});  // 5 pixels: no drag yet
  read(app);
  check(zoom.get() == crui::scale{} && drags == 0);
  panel.seen(std::array{point{80, 100}, point{160, 100}});
  read(app);
  check(zoom.get() == crui::scale{});  // past the limit: LVGL may still take it as a scroll
  read(app);
  check(zoom.get() == crui::scale{2 * LV_SCALE_NONE});  // twice as far apart, the whole way from where they landed
  check(heading.get() == crui::decidegrees{0});
  const exact own_now = own_point(sheet);
  // The middle of the fingers stood at (120, 100): the own point is twice as far from it.
  check(own_now.x - 120 == 2 * (own_before.x - 120) && own_now.y - 100 == 2 * (own_before.y - 100));
  panel.move(0, {110, 100});
  panel.move(1, {130, 100});
  read(app);
  check(zoom.get() == crui::scale{LV_SCALE_NONE / 2});  // half as far apart as at the landing
  check(own_point(sheet).x - 120 == (own_before.x - 120) / 2);
  lift_all(app, panel);
  check(drags == 1 && tile_clicks == 0);
  check(left_at.x.value == 0 && left_at.y.value == 0);  // a pinch throws nothing
  lv_obj_delete(holder.raw());
}

// The line between the fingers turns: the heading turns with it, clockwise for a growing number, and the
// sheet's own point turns about their middle.
// The scale after a pinch that starts from `start`.
crui::scale pinched_from(crui::scale start, crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  zoom = start;
  auto holder = owner();
  check(crui::spawn(follow_a_pinch(sheet), holder));
  panel.press(0, {100, 100});
  read(app);
  panel.press(1, {140, 100});
  read(app);
  panel.seen(std::array{point{80, 100}, point{160, 100}});
  read(app);
  read(app);
  const crui::scale after = zoom.get();
  lift_all(app, panel);
  lv_obj_delete(holder.raw());
  return after;
}

// A state that holds 0, or less, is no size to divide by: the pinch goes on as from the smallest scale. A
// division by zero gives no crash on every processor, so the place is what says it.
void a_scale_state_below_its_limits_is_no_divisor(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  const crui::scale from_the_limit = pinched_from(smallest, app, panel, sheet);
  check(from_the_limit.count == 2 * smallest.count);  // the fingers went twice as far apart
  for (const crui::scale outside : {crui::scale{0}, crui::scale{-5}})
    check(pinched_from(outside, app, panel, sheet) == from_the_limit);
}

void a_twist_turns_about_the_fingers(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_two_fingers(sheet), holder));
  panel.press(0, {100, 100});
  read(app);
  panel.press(1, {140, 100});
  read(app);
  const exact own_before = own_point(sheet);
  panel.move(0, {120, 80});  // the line that pointed right points down
  panel.move(1, {120, 120});
  read(app);
  read(app);
  check(heading.get() == crui::decidegrees{900} && zoom.get() == crui::scale{});
  const exact own_now = own_point(sheet);
  check(own_now.x - 120 == -(own_before.y - 100) && own_now.y - 100 == own_before.x - 120);
  panel.move(0, {100, 100});  // and back, past where it began: the heading begins again below a full turn
  panel.move(1, {140, 100});
  read(app);
  panel.move(0, {100, 110});
  panel.move(1, {140, 90});
  read(app);
  constexpr int tilted = 266;  // the arc tangent of 20 over 40, in tenths of a degree
  check(std::abs(heading.get().tenths - (full_turn - tilted)) <= 1);
  lift_all(app, panel);
  check(drags == 1);
  lv_obj_delete(holder.raw());
}

// What is under each finger stays under it while the fingers go apart, turn and move at once.
void what_is_under_the_fingers_stays(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  constexpr double close_enough = 1.5;  // pixels: the scale counts in 256ths and the heading in tenths of a degree
  constexpr int rounds = 60;
  auto holder = owner();
  check(crui::spawn(follow_two_fingers(sheet), holder));
  std::array at{point{110, 90}, point{170, 120}};
  panel.press(0, at[0]);
  read(app);
  panel.press(1, at[1]);
  read(app);
  const std::array held{under(sheet, at[0]), under(sheet, at[1])};
  double worst = 0;
  for (int i = 1; i <= rounds; ++i) {
    // A middle that wanders, fingers that go apart and come together, and a line that turns two thirds round.
    const double turn = i * (4.0 / rounds);
    const double half_apart = 34.0 + 22.0 * std::sin(i * 0.21);
    const double x = 140.0 + 0.9 * i;
    const double y = 105.0 + 12.0 * std::sin(i * 0.13);
    at = {point{static_cast<std::int32_t>(std::lround(x - half_apart * std::cos(turn))),
                static_cast<std::int32_t>(std::lround(y - half_apart * std::sin(turn)))},
          point{static_cast<std::int32_t>(std::lround(x + half_apart * std::cos(turn))),
                static_cast<std::int32_t>(std::lround(y + half_apart * std::sin(turn)))}};
    panel.move(0, at[0]);
    panel.move(1, at[1]);
    read(app);
    if (i < 3) continue;  // the drag begins
    worst = std::max({worst, apart(held[0], under(sheet, at[0])) * zoom.get().count / LV_SCALE_NONE,
                      apart(held[1], under(sheet, at[1])) * zoom.get().count / LV_SCALE_NONE});
  }
  std::printf("under the fingers: off by at most %.2f pixels\n", worst);
  check(worst <= close_enough);
  check(zoom.get() != crui::scale{} && heading.get() != crui::decidegrees{0});
  lift_all(app, panel);
  lv_obj_delete(holder.raw());
}

// Two fingers that go the same way move the sheet as one finger does.
void two_fingers_side_by_side_move(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_two_fingers(sheet), holder));
  panel.press(0, {100, 100});
  panel.press(1, {140, 110});
  read(app);
  read(app);
  panel.move(0, {115, 93});
  panel.move(1, {155, 103});
  read(app);
  read(app);
  check(across.get() == 15 * px && down_the_sheet.get() == -7 * px);
  check(zoom.get() == crui::scale{} && heading.get() == crui::decidegrees{0});
  lift_all(app, panel);
  check(drags == 1);
  lv_obj_delete(holder.raw());
}

// One finger on a touch drags as a pointer does.
void one_finger_drags(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_two_fingers(sheet), holder));
  panel.press(0, {100, 100});
  read(app);
  panel.move(0, {112, 106});
  read(app);
  read(app);
  check(across.get() == 12 * px && down_the_sheet.get() == 6 * px);
  panel.move(0, {130, 100});
  read(app);
  check(across.get() == 30 * px && down_the_sheet.get() == 0 * px);
  check(zoom.get() == crui::scale{} && heading.get() == crui::decidegrees{0});
  panel.move(0, {160, 100});
  read(app);
  panel.release(0);
  read(app);
  check(drags == 1 && left_at.x.value > 0);  // one finger throws
  lv_obj_delete(holder.raw());
}

// A second finger joins a drag that runs: nothing jumps when it lands, and it sizes at once, with no way to
// go first. When it leaves, the first finger drags on from where the sheet is.
void a_second_finger_joins_a_drag(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_two_fingers(sheet), holder));
  panel.press(0, {100, 100});
  read(app);
  panel.move(0, {120, 100});
  read(app);
  read(app);
  check(across.get() == 20 * px);
  panel.press(1, {160, 100});
  read(app);
  check(across.get() == 20 * px && down_the_sheet.get() == 0 * px && zoom.get() == crui::scale{});
  panel.move(1, {162, 100});  // 2 pixels: far below the limit of a drag
  read(app);
  check(zoom.get().count > LV_SCALE_NONE);
  panel.move(1, {200, 100});  // twice as far apart as when it landed
  read(app);
  check(zoom.get() == crui::scale{2 * LV_SCALE_NONE});
  const std::int32_t across_with_two = across.get().raw();
  panel.release(1);
  read(app);
  check(across.get().raw() == across_with_two && zoom.get() == crui::scale{2 * LV_SCALE_NONE});  // a lift moves nothing
  panel.move(0, {135, 104});
  read(app);
  check(across.get().raw() == across_with_two + 15 && down_the_sheet.get().raw() != 0);
  check(zoom.get() == crui::scale{2 * LV_SCALE_NONE});
  lift_all(app, panel);
  check(drags == 1);
  lv_obj_delete(holder.raw());
}

// The last finger of a pinch slides as it goes: a lift just after the other finger left throws nothing, and
// a finger that drags on for a while throws again.
void a_staggered_lift_is_no_throw(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_two_fingers(sheet), holder));
  panel.press(0, {100, 100});
  panel.press(1, {140, 100});
  read(app);
  read(app);
  panel.move(0, {80, 100});
  panel.move(1, {170, 100});
  read(app);
  read(app);
  panel.release(1);
  read(app);
  panel.move(0, {60, 96});  // it slides as it lifts
  read(app);
  panel.release(0);
  read(app);
  check(drags == 1 && left_at.x.value == 0 && left_at.y.value == 0);
  lv_obj_delete(holder.raw());

  reset();
  holder = owner();
  check(crui::spawn(follow_two_fingers(sheet), holder));
  panel.press(0, {100, 100});
  panel.press(1, {140, 100});
  read(app);
  read(app);
  panel.move(0, {80, 100});
  panel.move(1, {170, 100});
  read(app);
  read(app);
  panel.release(1);
  read(app);
  constexpr int reads_on = 6;  // longer than the 150 ms a speed is taken from
  for (int i = 1; i <= reads_on; ++i) {
    panel.move(0, {80 + 12 * i, 100});
    read(app);
  }
  panel.release(0);
  read(app);
  check(drags == 1 && left_at.x.value > 0);
  lv_obj_delete(holder.raw());
}

// Each direction of a drag, a scale and a heading are asked for one at a time: the limits that a state may
// have, and a heading that passes 0 either way.
static_assert(crui::detail::most_scale_count == 1 << 20);
void limits_that_are_a_range() {
  constexpr std::int32_t most = 1 << 20;  // what a step holds
  static_cast<void>(crui::with_pinch(zoom, crui::scale{1}, crui::scale{most}));
  static_cast<void>(crui::with_pinch(zoom, crui::scale{most}, crui::scale{most}));
  static_cast<void>(crui::with_pinch(zoom, crui::scale{5}, crui::scale{5}));
}

void a_heading_goes_round() {
  reset();
  const auto whole = crui::with_twist(whole_degrees).axis;
  const auto step = [&](std::int32_t by) {
    whole.step(whole.state, by, whole.low, whole.high);
    return whole_degrees.get();
  };
  check(step(0) == 0 * deg && step(1) == 1 * deg && step(-1) == 0 * deg);
  check(step(-1) == 359 * deg && step(1) == 0 * deg);
  const auto fine = crui::with_twist(heading).axis;
  fine.step(fine.state, -1, fine.low, fine.high);
  check(heading.get() == crui::decidegrees{full_turn - 1});
  fine.step(fine.state, 1, fine.low, fine.high);
  check(heading.get() == crui::decidegrees{0});
}

// A drag of a scale asks nothing of a direction it does not move; a percentage in a direction it does move
// is refused when two fingers move with it (a violation case above).
crui::task<> follow_a_scale_and_one_way(crui::obj sheet, bool sideways) {
  co_await crui::dragged(sheet, {.scale = crui::with_pinch(zoom, smallest, largest),
                                 .x = sideways ? crui::with_finger(across, -far * px, far * px) : crui::detail::drag_axis{},
                                 .y = sideways ? crui::detail::drag_axis{} : crui::with_finger(down_the_sheet, -far * px, far * px)});
  ++drags;
}
void a_scale_needs_one_direction_only(crui::application& app, crui::obj sheet) {
  for (const bool sideways : {true, false}) {
    reset();
    auto holder = owner();
    check(crui::spawn(follow_a_scale_and_one_way(sheet, sideways), holder));
    read(app);
    lv_obj_delete(holder.raw());
  }
}

// With a way of one pixel to start after, a finger that rests has gone nowhere: the press stays a tap, with
// one direction or the other.
crui::task<> follow_from_the_first_pixel(crui::obj sheet, bool sideways) {
  co_await crui::dragged(sheet, {.scale = crui::with_pinch(zoom, smallest, largest),
                                 .starts_after = 1 * px,
                                 .x = sideways ? crui::with_finger(across, -far * px, far * px) : crui::detail::drag_axis{},
                                 .y = sideways ? crui::detail::drag_axis{} : crui::with_finger(down_the_sheet, -far * px, far * px)});
  ++drags;
}
void a_finger_at_rest_is_a_tap(crui::application& app, crui::touch<>& panel, crui::obj sheet, crui::obj tile) {
  for (const bool sideways : {true, false}) {
    reset();
    auto holder = owner();
    check(crui::spawn(follow_from_the_first_pixel(sheet, sideways), holder));
    panel.press(0, middle(tile));
    for (int i = 0; i < 3; ++i) read(app);
    lift_all(app, panel);
    check(tile_clicks == 1 && drags == 0);
    lv_obj_delete(holder.raw());
  }
}

// One finger flings the sheet, each read a few milliseconds after the one before: all of it in less than the
// 150 ms of a throw.
void fling(crui::application& app, crui::touch<>& panel) {
  constexpr int quick_ms = 5;
  const auto quick = [&] {
    app.advance(quick_ms * ms);
    app.step();
  };
  panel.press(0, {60, 100});
  quick();
  for (int i = 1; i <= 3; ++i) {
    panel.move(0, {60 + 30 * i, 100});
    quick();
  }
  panel.release(0);
  quick();
}

// The first fling of a program is thrown: no two fingers have left yet. It runs first, while the clock is
// still within the 150 ms of its start.
void the_first_fling_of_a_program_is_thrown(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_two_fingers(sheet), holder));
  fling(app, panel);
  check(drags == 1 && left_at.x.value > 0);
  lv_obj_delete(holder.raw());
}

// Two fingers that only tapped leave nothing behind: a fling right after them is thrown.
void a_fling_after_two_fingers_is_thrown(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_two_fingers(sheet), holder));
  panel.press(0, {100, 100});
  panel.press(1, {140, 100});
  read(app);
  read(app);
  lift_all(app, panel);
  check(drags == 0);
  fling(app, panel);
  check(drags == 1 && left_at.x.value > 0);
  lv_obj_delete(holder.raw());
}

// Two fingers that leave together while they move throw nothing.
void two_fingers_that_leave_together_throw_nothing(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_two_fingers(sheet), holder));
  panel.press(0, {60, 100});
  panel.press(1, {100, 130});
  read(app);
  read(app);
  for (int i = 1; i <= 4; ++i) {
    panel.move(0, {60 + 30 * i, 100});
    panel.move(1, {100 + 30 * i, 130});
    read(app);
  }
  check(panel.seen({}));  // one report with no point: both lift at once
  read(app);
  check(drags == 1 && left_at.x.value == 0 && left_at.y.value == 0);
  lv_obj_delete(holder.raw());
}

// A finger that stays after the other has a speed again once the 150 ms of a throw have passed, to the
// millisecond.
void a_throw_comes_back_after_its_window(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_two_fingers(sheet), holder));
  panel.press(0, {60, 100});
  panel.press(1, {100, 100});
  read(app);
  read(app);
  panel.move(0, {30, 100});
  panel.move(1, {130, 100});
  read(app);
  read(app);
  panel.release(1);
  read(app);  // the finger leaves: 150 ms from here
  panel.move(0, {80, 100});
  read(app);
  app.advance(70 * ms);
  panel.release(0);
  read(app);
  check(drags == 1 && left_at.x.value > 0);
  lv_obj_delete(holder.raw());
}

// A state that is animated while a drag holds still goes on with its animation: only the start of the drag
// ends one.
void an_animation_started_during_a_drag_runs(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_one_finger(sheet), holder));
  panel.press(0, {60, 100});
  read(app);
  panel.move(0, {100, 100});
  read(app);
  read(app);
  const crui::length from = across.get();
  check(crui::spawn(move_to(across, 500 * px), holder));
  for (int i = 0; i < 4; ++i) read(app);
  check(across.get() != from);
  lift_all(app, panel);
  lv_obj_delete(holder.raw());
}

// Fingers that close past the smallest scale place the sheet as that scale does, not as the fingers would.
void a_pinch_below_its_limit_places_as_the_limit(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_two_fingers(sheet), holder));
  panel.press(0, {100, 100});
  read(app);
  panel.press(1, {140, 100});
  read(app);
  const exact own_before = own_point(sheet);
  panel.seen(std::array{point{119, 100}, point{121, 100}});  // a twentieth as far apart
  read(app);
  read(app);
  check(zoom.get() == smallest);
  const exact own_now = own_point(sheet);
  constexpr double part = 0.25;  // the smallest scale of the sheet's own
  check(std::abs((own_now.x - 120) - (own_before.x - 120) * part) <= 1);
  check(std::abs((own_now.y - 100) - (own_before.y - 100) * part) <= 1);
  lift_all(app, panel);
  lv_obj_delete(holder.raw());
}

// A twist with .y alone moves the sheet down or up by where its middle goes; the direction that nothing
// follows stays in the middle of the widget, to the pixel.
crui::task<> follow_a_twist_and_one_way(crui::obj sheet) {
  co_await crui::dragged(sheet, {.turn = crui::with_twist(heading), .y = crui::with_finger(down_the_sheet, -far * px, far * px)});
  ++drags;
}
void a_twist_with_one_direction_turns_about_the_middle(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_a_twist_and_one_way(sheet), holder));
  const exact own_before = own_point(sheet);
  panel.press(0, {100, 100});
  read(app);
  panel.press(1, {140, 100});
  read(app);
  panel.move(0, {120, 80});
  panel.move(1, {120, 120});
  read(app);
  read(app);
  check(heading.get() == crui::decidegrees{900});
  check(own_point(sheet).y - 100 == own_before.x - 120);
  lift_all(app, panel);
  lv_obj_delete(holder.raw());
}

// The scale stops at its limits while the fingers go on, and comes back as soon as they do.
void a_scale_stays_between_its_limits(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_a_pinch(sheet), holder));
  panel.press(0, {150, 100});
  panel.press(1, {160, 100});
  read(app);
  read(app);
  panel.move(0, {60, 100});
  panel.move(1, {260, 100});  // twenty times as far apart
  read(app);
  read(app);
  check(zoom.get() == largest);
  panel.move(0, {110, 100});
  panel.move(1, {210, 100});  // half of that
  read(app);
  check(zoom.get() == crui::scale{largest.count / 2});
  panel.move(0, {150, 100});
  panel.move(1, {151, 100});
  read(app);
  check(zoom.get() == smallest);
  lift_all(app, panel);
  check(drags == 1);
  lv_obj_delete(holder.raw());
}

// A heading in whole degrees follows a twist of less than a degree a read: the tenths are kept.
void a_slow_twist_turns_whole_degrees(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  constexpr int rounds = 80;
  constexpr double radius = 90.0;
  constexpr double degrees_a_read = 0.4;
  constexpr double degrees_a_radian = 180.0 / std::numbers::pi;
  auto holder = owner();
  check(crui::spawn(follow_a_twist(sheet), holder));
  const auto finger = [&](int i, double side) {
    const double turn = i * degrees_a_read / degrees_a_radian;
    return point{static_cast<std::int32_t>(std::lround(150 + side * radius * std::cos(turn))),
                 static_cast<std::int32_t>(std::lround(110 + side * radius * std::sin(turn)))};
  };
  panel.press(0, finger(0, -1));
  panel.press(1, finger(0, 1));
  read(app);
  for (int i = 1; i <= rounds; ++i) {
    panel.move(0, finger(i, -1));
    panel.move(1, finger(i, 1));
    read(app);
  }
  std::printf("a slow twist: %d degrees\n", whole_degrees.get().degrees);
  check(std::abs(whole_degrees.get().degrees - static_cast<int>(rounds * degrees_a_read)) <= 1);
  lift_all(app, panel);
  check(drags == 1);
  lv_obj_delete(holder.raw());
}

// A pointer of one finger moves the two directions of such a drag, and leaves the scale and the heading.
void a_pointer_drags_what_two_fingers_drag(crui::application& app, crui::pointer<>& mouse, crui::obj sheet) {
  reset();
  auto holder = owner();
  check(crui::spawn(follow_two_fingers(sheet), holder));
  mouse.press({100, 100});
  read(app);
  mouse.move({125, 110});
  read(app);
  read(app);
  check(across.get() == 25 * px && down_the_sheet.get() == 10 * px && zoom.get() == crui::scale{});
  mouse.release();
  read(app);
  check(drags == 1);
  lv_obj_delete(holder.raw());
}

// A watcher of a state may end the task, and with it the drag: no state after it is moved.
constinit lv_obj_t* ends_the_task = nullptr;
void end_the_task(crui::scale now) {
  if (now != crui::scale{} && ends_the_task != nullptr) lv_obj_delete(std::exchange(ends_the_task, nullptr));
}
int later_moves = 0;
void count_turn(crui::decidegrees) { ++later_moves; }
void count_way(crui::length) { ++later_moves; }
crui::task<> follow_with_its_own_states(crui::obj sheet) {
  crui::state<crui::scale> size{crui::scale{}};
  crui::state<crui::decidegrees> turn{crui::decidegrees{0}};
  crui::state<crui::length> x{0 * px};
  crui::state<crui::length> y{0 * px};
  crui::effect ends{&end_the_task, size};
  crui::effect turns{&count_turn, turn};
  crui::effect goes{&count_way, x};
  crui::effect falls{&count_way, y};
  check(ends.start() && turns.start() && goes.start() && falls.start());
  later_moves = 0;
  co_await crui::dragged(sheet, {.scale = crui::with_pinch(size, smallest, largest),
                                 .turn = crui::with_twist(turn),
                                 .x = crui::with_finger(x, -far * px, far * px),
                                 .y = crui::with_finger(y, -far * px, far * px)});
  ++drags;
}

void a_state_of_the_task_may_end_the_task(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  reset();
  auto holder = owner();
  ends_the_task = holder.raw();
  check(crui::spawn(follow_with_its_own_states(sheet), holder));
  panel.press(0, {100, 100});
  panel.press(1, {140, 100});
  read(app);
  read(app);
  panel.move(0, {90, 80});  // apart, turned and moved
  panel.move(1, {170, 130});
  read(app);
  read(app);
  check(ends_the_task == nullptr && later_moves == 0 && drags == 0);
  lift_all(app, panel);
}

// Fingers that land, move and lift in any order: LVGL's pointer goes no farther in a read than a finger
// that stayed down, every state stays where it may be, and the tap after it clicks once.
std::uint32_t seed = 0x2026'1221;
std::uint32_t any(std::uint32_t below) {
  constexpr std::uint32_t multiplier = 1664525;  // Numerical Recipes' linear congruential generator
  constexpr std::uint32_t increment = 1013904223;
  constexpr int low_bits = 8;
  seed = seed * multiplier + increment;
  return (seed >> low_bits) % below;
}

struct walk {
  std::array<point, 2> at{};
  std::array<bool, 2> down{};
};

// One step of the walk; how far a finger that stayed down went at most.
std::int32_t walk_on(crui::touch<>& panel, walk& w) {
  constexpr std::uint32_t kinds = 8;
  constexpr std::int32_t most = 14;
  std::int32_t farthest = 0;
  for (std::size_t f = 0; f < w.at.size(); ++f) {
    const std::uint32_t kind = any(kinds);
    if (kind == 0) {  // lands or lifts
      w.down[f] = !w.down[f];
      if (w.down[f]) w.at[f] = {static_cast<std::int32_t>(40 + any(240)), static_cast<std::int32_t>(40 + any(160))};
      panel.feed(f, w.at[f], w.down[f] ? crui::contact::pressed : crui::contact::released);
      continue;
    }
    if (!w.down[f] || kind == 1) continue;  // rests
    const point by{static_cast<std::int32_t>(any(2 * most + 1)) - most, static_cast<std::int32_t>(any(2 * most + 1)) - most};
    w.at[f] = {std::clamp(w.at[f].x + by.x, 0, width - 1), std::clamp(w.at[f].y + by.y, 0, height - 1)};
    farthest = std::max({farthest, std::abs(by.x), std::abs(by.y)});
    panel.move(f, w.at[f]);
  }
  return farthest;
}

// What holds after every read of the walk: the device's own step is no longer than the way of a finger that
// stayed down (the pointer LVGL gets is held on the display, so the step is the one to look at),
bool no_jump(const crui::detail::touch_core& core, bool was_down, std::int32_t farthest) {
  if (!was_down || !core.seen.any()) return true;
  return std::abs(core.step.x) <= farthest && std::abs(core.step.y) <= farthest;
}

// the scale and the heading are where they may be,
bool states_in_limits() {
  const std::int32_t size = zoom.get().count;
  const std::int32_t turn = heading.get().tenths;
  return size >= smallest.count && size <= largest.count && turn >= 0 && turn < full_turn;
}

// and LVGL's pointer is on the display.
bool on_the_display(point at) { return at.x >= 0 && at.x < width && at.y >= 0 && at.y < height; }

void any_fingers_leave_a_whole_drag(crui::application& app, crui::touch<>& panel, crui::obj sheet, crui::obj tile) {
  reset();
  constexpr int rounds = 4000;
  constexpr int most_waits = 10;
  auto holder = owner();
  walk w;
  bool held = true;
  bool was_down = false;
  int waits = 0;
  for (int i = 0; i < rounds; ++i) {
    if (drags == waits) {  // the wait before ended, or none began yet
      check(crui::spawn(follow_two_fingers(sheet), holder));
      ++waits;
    }
    const std::int32_t farthest = walk_on(panel, w);
    read(app);
    const auto* core = crui::detail::touch_of(panel.raw());
    held = held && no_jump(*core, was_down, farthest) && states_in_limits() && on_the_display(pointer_of(panel));
    was_down = core->seen.any();
  }
  check(held && waits > most_waits);
  std::printf("a walk of %d reads: %d drags\n", rounds, drags);
  lift_all(app, panel);
  lv_obj_delete(holder.raw());
  read(app);
  const int clicks_before = tile_clicks;
  panel.press(0, middle(tile));
  read(app);
  panel.release(0);
  read(app);
  check(tile_clicks == clicks_before + 1);
}

// A touch costs LVGL's heap what a pointer costs, and a drag of two fingers leaves nothing behind.
void nothing_is_left(crui::application& app, crui::touch<>& panel, crui::obj sheet) {
  const auto round = [&] {
    reset();
    auto holder = owner();
    check(crui::spawn(follow_two_fingers(sheet), holder));
    panel.press(0, {100, 100});
    panel.press(1, {140, 100});
    read(app);
    read(app);
    panel.move(0, {80, 90});
    panel.move(1, {170, 120});
    read(app);
    read(app);
    lift_all(app, panel);
    lv_obj_delete(holder.raw());
    read(app);
  };
  round();  // the first rounds may allocate or free what LVGL keeps
  round();
  const auto before = app.heap();
  round();
  check(app.heap().used == before.used);
}

int violation(crui::obj sheet, std::string_view which) {
  using namespace std::string_view_literals;
  static crui::state<crui::length> share{crui::length{10 * pct}};
  if (which == "too_large"sv) static_cast<void>(crui::with_pinch(zoom, smallest, crui::scale{(1 << 20) + 1}));
  if (which == "negative_size"sv) static_cast<void>(crui::with_pinch(zoom, crui::scale{-1}, largest));
  if (which == "percent_under_a_twist"sv)
    static_cast<void>(crui::dragged(sheet, {.turn = crui::with_twist(heading),
                                            .y = crui::with_finger(share, crui::length{0 * pct}, crui::length{50 * pct})}));
  if (which == "limits_out_of_order"sv) static_cast<void>(crui::with_pinch(zoom, largest, smallest));
  if (which == "no_size"sv) static_cast<void>(crui::with_pinch(zoom, crui::scale{0}, largest));
  if (which == "percent_under_two_fingers"sv)
    static_cast<void>(crui::dragged(sheet, {.scale = crui::with_pinch(zoom, smallest, largest),
                                            .x = crui::with_finger(share, crui::length{0 * pct}, crui::length{50 * pct})}));
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  crui::touch panel{display};
  crui::pointer mouse{display};
  read(app);  // the layout: the widgets get their places
  const crui::obj sheet = root->get<"sheet">();
  const crui::obj tile = root->get<"tile">();
  if (argc == 2) return violation(sheet, argv[1]);

  the_first_fling_of_a_program_is_thrown(app, panel, sheet);
  a_pinch_sizes_about_the_fingers(app, panel, sheet);
  a_scale_state_below_its_limits_is_no_divisor(app, panel, sheet);
  a_twist_turns_about_the_fingers(app, panel, sheet);
  what_is_under_the_fingers_stays(app, panel, sheet);
  two_fingers_side_by_side_move(app, panel, sheet);
  one_finger_drags(app, panel, sheet);
  the_pointer_stays_on_the_display(app, panel, sheet);
  a_second_finger_joins_a_drag(app, panel, sheet);
  a_staggered_lift_is_no_throw(app, panel, sheet);
  a_scale_stays_between_its_limits(app, panel, sheet);
  a_pinch_below_its_limit_places_as_the_limit(app, panel, sheet);
  a_twist_with_one_direction_turns_about_the_middle(app, panel, sheet);
  limits_that_are_a_range();
  a_heading_goes_round();
  a_scale_needs_one_direction_only(app, sheet);
  a_finger_at_rest_is_a_tap(app, panel, sheet, tile);
  a_fling_after_two_fingers_is_thrown(app, panel, sheet);
  two_fingers_that_leave_together_throw_nothing(app, panel, sheet);
  a_throw_comes_back_after_its_window(app, panel, sheet);
  an_animation_started_during_a_drag_runs(app, panel, sheet);
  a_slow_twist_turns_whole_degrees(app, panel, sheet);
  a_pointer_drags_what_two_fingers_drag(app, mouse, sheet);
  a_state_of_the_task_may_end_the_task(app, panel, sheet);
  any_fingers_leave_a_whole_drag(app, panel, sheet, tile);
  nothing_is_left(app, panel, sheet);

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
