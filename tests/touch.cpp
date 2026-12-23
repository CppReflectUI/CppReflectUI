// editor-check: skip, the test names the internals of two fingers, which the stubs do not declare
// crui::touch: a panel that knows two fingers. LVGL sees one pointer that never jumps, a second finger ends
// the press of the first, and a chip's report is paired with the fingers. The panel is fed finger by finger,
// one read of LVGL for each. What two fingers do to a drag is in dragged_two.cpp.
#include <crui/touch.hpp>
#include <crui/crui.hpp>
#include <crui/gesture.hpp>
#include <crui/pointer.hpp>

#include "check.hpp"
#include "full_heap.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string_view>
#include <type_traits>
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

constinit crui::frame<320, 240> frame;

// The deduced touch: a queue of 16 samples.
static_assert(std::is_same_v<decltype(crui::touch{std::declval<crui::display&>()}), crui::touch<16>>);
static_assert(!std::is_copy_constructible_v<crui::touch<>> && !std::is_move_constructible_v<crui::touch<>>);
static_assert(crui::detail::touch_capacity<256> && !crui::detail::touch_capacity<257> && !crui::detail::touch_capacity<0>);
static_assert(crui::touch<>::fingers == 2);
static_assert(crui::detail::touch_capacity<1> && crui::detail::touch_capacity<2>);

// A report that numbers nothing: each point is the finger it is nearest to.
constexpr crui::detail::fingers both{.at = {point{50, 50}, point{200, 60}}, .down = {true, true}};
static_assert(crui::detail::paired(both, std::array{point{52, 51}, point{198, 66}}).at == std::array{point{52, 51}, point{198, 66}});
static_assert(crui::detail::paired(both, std::array{point{198, 66}, point{52, 51}}).at == std::array{point{52, 51}, point{198, 66}});
static_assert(crui::detail::paired(both, std::array{point{199, 61}}).down == std::array{false, true});  // the first lifted
static_assert(crui::detail::paired(both, std::array{point{51, 49}}).down == std::array{true, false});
static_assert(!crui::detail::paired(both, std::span<const point>{}).any());
// A third point, listed before the two fingers, is the one left out.
static_assert(crui::detail::paired(both, std::array{point{300, 300}, point{52, 51}, point{198, 66}}).at ==
              std::array{point{52, 51}, point{198, 66}});
static_assert(crui::detail::paired(both, std::array{point{52, 51}, point{300, 300}, point{198, 66}}).at ==
              std::array{point{52, 51}, point{198, 66}});
constexpr crui::detail::fingers second_only{.at = {point{50, 50}, point{200, 60}}, .down = {false, true}};
// A point that comes while one finger is down is the other finger, wherever it lands.
static_assert(crui::detail::paired(second_only, std::array{point{199, 61}, point{190, 70}}).at ==
              std::array{point{190, 70}, point{199, 61}});
static_assert(crui::detail::paired({}, std::array{point{9, 9}}).down == std::array{true, false});  // a first finger is finger 0

// How far apart, squared, and what a report costs: both ways count.
static_assert(crui::detail::apart({10, 20}, {13, 24}) == 25 && crui::detail::apart({13, 24}, {10, 20}) == 25);
static_assert(crui::detail::cost(both, std::array{point{53, 54}, point{200, 61}}) == 26);
static_assert(crui::detail::cost(second_only, std::array{point{0, 0}, point{203, 64}}) == 25);
static_assert(crui::detail::nearest_finger(both, point{125, 55}) == 0);  // as near to both: the first
// Two orders that cost the same: the points stay as the chip listed them.
constexpr crui::detail::fingers level{.at = {point{0, 0}, point{10, 0}}, .down = {true, true}};
static_assert(crui::detail::paired(level, std::array{point{5, 5}, point{5, -5}}).at == std::array{point{5, 5}, point{5, -5}});
static_assert(crui::detail::paired(level, std::array{point{5, -5}, point{5, 5}}).at == std::array{point{5, -5}, point{5, 5}});
// Of more points than fingers, two different ones are taken, the pair with the least way; of pairs that cost
// the same, the first.
constexpr crui::detail::fingers close_by{.at = {point{0, 0}, point{1, 0}}, .down = {true, true}};
static_assert(crui::detail::paired(close_by, std::array{point{0, 0}, point{100, 0}, point{200, 0}}).at ==
              std::array{point{0, 0}, point{100, 0}});
static_assert(crui::detail::paired(level, std::array{point{0, 0}, point{10, 5}, point{10, -5}}).at ==
              std::array{point{0, 0}, point{10, 5}});
static_assert(crui::detail::paired(level, std::array{point{0, 0}, point{50, 0}, point{30, 0}, point{10, 0}}).at ==
              std::array{point{0, 0}, point{10, 0}});
static_assert(crui::detail::paired(level, std::array{point{0, 0}, point{90, 0}, point{10, 0}, point{40, 0}}).at ==
              std::array{point{0, 0}, point{10, 0}});

// A board that only takes a feed, or only gives it back, is no feeder.
struct only_attached {
  void attach(crui::touch_feed) {}
};
struct only_detached {
  void detach(crui::touch_feed) {}
};
static_assert(!crui::touch_feeder<only_attached> && !crui::touch_feeder<only_detached>);

int hold_result = -1;
constexpr int hold_ms = 400;
crui::task<> hold_the_tile(crui::obj tile) { hold_result = co_await crui::hold(tile, hold_ms * ms) ? 1 : 0; }

constexpr int read_ms = 40;

// One read of LVGL, `read_ms` after the one before.
void read(crui::application& app) {
  app.advance(read_ms * ms);
  app.step();
}

void reset() {
  tile_clicks = 0;
  hold_result = -1;
}

// What a task of a test belongs to: a widget that no press finds.
crui::obj owner() {
  auto holder = crui::screen_active().add<"obj">();
  lv_obj_set_hidden(holder.raw(), true);
  return holder;
}

bool pressed(crui::obj widget) { return lv_obj_has_state(widget.raw(), LV_STATE_PRESSED); }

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

// LVGL's pointer is where the first finger came down. A finger that lands or lifts moves it nowhere, and it
// goes by the mean way of the fingers that stay down.
void lvgl_sees_one_pointer_that_never_jumps(crui::application& app, crui::touch<>& panel) {
  reset();
  check(panel.press(0, {60, 40}));
  read(app);
  check(pointer_of(panel) == point{60, 40} && lv_indev_get_state(panel.raw()) == LV_INDEV_STATE_PRESSED);
  check(panel.press(1, {200, 150}));
  read(app);
  check(pointer_of(panel) == point{60, 40});  // a second finger landed
  check(panel.move(1, {220, 170}));
  read(app);
  check(pointer_of(panel) == point{70, 50});  // half of its way: the first stood still
  check(panel.move(0, {50, 30}) && panel.move(1, {230, 180}));
  read(app);
  check(pointer_of(panel) == point{70, 50});  // apart by the same way: a pinch stays where it is
  check(panel.release(0));
  read(app);
  check(pointer_of(panel) == point{70, 50} && lv_indev_get_state(panel.raw()) == LV_INDEV_STATE_PRESSED);
  check(panel.move(1, {240, 175}));
  read(app);
  check(pointer_of(panel) == point{80, 45});  // the finger that is left, alone
  check(panel.release(1));
  read(app);
  check(lv_indev_get_state(panel.raw()) == LV_INDEV_STATE_RELEASED);
  // The second finger may come first and stay last.
  check(panel.press(1, {100, 100}));
  read(app);
  check(pointer_of(panel) == point{100, 100});
  check(panel.press(0, {20, 20}) && panel.release(1));
  read(app);
  check(pointer_of(panel) == point{100, 100} && lv_indev_get_state(panel.raw()) == LV_INDEV_STATE_PRESSED);
  lift_all(app, panel);
}

// One finger is a pointer: a tap clicks.
void one_finger_taps(crui::application& app, crui::touch<>& panel, crui::obj tile) {
  reset();
  panel.press(0, middle(tile));
  read(app);
  check(pressed(tile));
  panel.release(0);
  read(app);
  check(tile_clicks == 1 && !pressed(tile));
  panel.press(1, middle(tile));  // whichever finger it is
  read(app);
  panel.release(1);
  read(app);
  check(tile_clicks == 2);
}

// A second finger ends the press of the first: the widget is no longer pressed and the release clicks
// nothing, in whichever order the fingers leave. The tap after it clicks once.
void a_second_finger_is_no_tap(crui::application& app, crui::touch<>& panel, crui::obj tile) {
  reset();
  const point at = middle(tile);
  for (const std::size_t first_to_leave : {std::size_t{0}, std::size_t{1}}) {
    panel.press(0, at);
    read(app);
    check(pressed(tile));
    panel.press(1, {at.x + 30, at.y});
    read(app);
    check(!pressed(tile));
    panel.release(first_to_leave);
    read(app);
    panel.release(1 - first_to_leave);
    read(app);
    check(tile_clicks == 0);
  }
  panel.press(0, at);
  read(app);
  panel.release(0);
  read(app);
  check(tile_clicks == 1);
  panel.press(0, at);
  read(app);
  panel.release(0);
  read(app);
  check(tile_clicks == 2);
}

// Both fingers in one read are no tap either.
void two_fingers_at_once_are_no_tap(crui::application& app, crui::touch<>& panel, crui::obj tile) {
  reset();
  const point at = middle(tile);
  panel.seen(std::array{at, point{at.x + 30, at.y}});
  read(app);
  read(app);
  check(!pressed(tile));
  panel.seen({});
  read(app);
  check(tile_clicks == 0);
}

// A hold ends when a second finger comes, as it ends when a scroll takes the press.
void a_second_finger_ends_a_hold(crui::application& app, crui::touch<>& panel, crui::obj tile) {
  reset();
  auto holder = owner();
  check(crui::spawn(hold_the_tile(tile), holder));
  const point at = middle(tile);
  panel.press(0, at);
  read(app);
  read(app);
  check(hold_result == -1);
  panel.press(1, {at.x + 30, at.y});
  read(app);
  check(hold_result == 0);
  for (int i = 0; i * read_ms < 2 * hold_ms; ++i) read(app);
  check(hold_result == 0);
  lift_all(app, panel);
  check(tile_clicks == 0);
  lv_obj_delete(holder.raw());
}

// A chip that numbers nothing reports its points in any order: the fingers stay who they are.
void a_report_keeps_its_fingers(crui::application& app, crui::touch<>& panel) {
  reset();
  check(panel.seen(std::array{point{60, 40}}));
  read(app);
  check(panel.seen(std::array{point{200, 150}, point{60, 40}}));  // the new point first
  read(app);
  check(pointer_of(panel) == point{60, 40});
  check(panel.seen(std::array{point{62, 40}, point{204, 150}}));  // and now the other way round
  read(app);
  check(pointer_of(panel) == point{63, 40});  // the mean of 2 and 4
  const auto* core = crui::detail::touch_of(panel.raw());
  check(core != nullptr && core->seen.at == std::array{point{62, 40}, point{204, 150}});
  check(panel.seen(std::array{point{204, 152}}));  // the first lifted
  read(app);
  check(core->seen.down == std::array{false, true} && pointer_of(panel) == point{63, 42});
  check(!panel.seen(std::array{point{1, 1}, point{2, 2}, point{3, 3}}));  // a third point is left out, and said
  read(app);
  check(panel.seen({}));
  read(app);
  check(lv_indev_get_state(panel.raw()) == LV_INDEV_STATE_RELEASED);
}

//! [fed]
// A host that knows which finger is which numbers them, and says what each one did.
void spread(crui::touch<>& panel) {
  panel.press(0, {140, 120});
  panel.press(1, {180, 120});
  panel.move(0, {100, 120});
  panel.move(1, {220, 120});
}

// A chip that numbers nothing hands its whole report, in any order: each point is the finger it is nearest to.
void report(crui::touch<>& panel, std::span<const crui::point> points) { panel.seen(points); }
//! [fed]

// Both ways of feeding end in the same picture of the fingers.
void a_host_numbers_its_fingers(crui::application& app, crui::touch<>& panel) {
  reset();
  spread(panel);
  read(app);
  const auto* core = crui::detail::touch_of(panel.raw());
  check(core != nullptr && core->seen.at == std::array{point{100, 120}, point{220, 120}});
  check(core != nullptr && core->seen.down == std::array{true, true});
  report(panel, std::array{point{224, 120}, point{96, 120}});
  read(app);
  check(core != nullptr && core->seen.at == std::array{point{96, 120}, point{224, 120}});
  report(panel, {});
  read(app);
  check(lv_indev_get_state(panel.raw()) == LV_INDEV_STATE_RELEASED);
}

// A finger past the two is refused, and a finger that does not touch moves nothing.
void only_two_fingers(crui::application& app, crui::touch<>& panel) {
  reset();
  check(!panel.press(2, {10, 10}) && !panel.move(2, {10, 10}) && !panel.release(2));
  check(!panel.press(3, {10, 10}) && !panel.move(3, {10, 10}) && !panel.release(3));
  check(!panel.feed(2, {10, 10}, crui::contact::pressed));
  check(panel.move(0, {10, 10}));
  read(app);
  check(lv_indev_get_state(panel.raw()) == LV_INDEV_STATE_RELEASED);
  check(crui::detail::touch_of(panel.raw()) != nullptr);
}

// A pointer of one finger is no touch.
void a_pointer_is_no_touch(crui::pointer<>& mouse) { check(crui::detail::touch_of(mouse.raw()) == nullptr); }

// A full queue folds a move into its newest sample, and never across a landing or a lift.
void a_full_queue_keeps_landings_and_lifts(crui::application& app, crui::display& display) {
  reset();
  crui::touch<2> small{display};
  check(small.press(0, {30, 30}));
  check(small.move(0, {40, 30}));
  check(small.move(0, {55, 30}));   // full: folded into the move before
  check(!small.press(1, {90, 90}));  // full, and a landing folds into nothing
  read(app);
  const auto* core = crui::detail::touch_of(small.raw());
  check(core->seen.at[0] == point{55, 30} && core->seen.down == std::array{true, false});
  check(small.press(1, {90, 90}));
  check(small.move(1, {95, 90}) && small.move(0, {56, 30}));  // folded: the same fingers touch
  check(!small.release(0));
  read(app);
  check(core->seen.down == std::array{true, true} && core->seen.at == std::array{point{56, 30}, point{95, 90}});
  small.release(0);
  small.release(1);
  read(app);
  check(!core->seen.any());
}

// A platform object feeds a touch through what it gets, and is told when the touch ends.
struct board {
  crui::touch_feed feed{};
  int attached = 0;
  int detached = 0;
  void attach(crui::touch_feed to) {
    feed = to;
    ++attached;
  }
  void detach(crui::touch_feed from) {
    if (feed == from) feed = {};
    ++detached;
  }
};
static_assert(crui::touch_feeder<board> && !crui::touch_feeder<int>);
static_assert(std::is_same_v<decltype(crui::touch{std::declval<crui::display&>(), std::declval<board&>()}), crui::touch<16>>);

void a_platform_feeds_a_touch(crui::application& app, crui::display& display, crui::obj tile) {
  reset();
  board desk;
  check(!desk.feed);
  {
    crui::touch fed{display, desk};
    check(desk.attached == 1 && desk.feed);
    check(desk.feed(0, middle(tile), crui::contact::pressed));
    read(app);
    check(pressed(tile));
    check(desk.feed(0, middle(tile), crui::contact::released));
    read(app);
    check(tile_clicks == 1);
    check(desk.feed.seen(std::array{middle(tile)}));
    read(app);
    check(desk.feed.seen({}));
    read(app);
    check(tile_clicks == 2);
    check(!desk.feed(2, {0, 0}, crui::contact::pressed));
  }
  check(desk.detached == 1 && !desk.feed);
  constexpr crui::gesture_limits limits{};
  crui::touch with_limits{display, limits};
  crui::touch fed_with_limits{display, desk, limits};
  check(desk.attached == 2);
}

// A point in the sheet beside the tile.
constexpr point beside{250, 200};

std::uint32_t handlers_of(crui::obj widget) { return lv_obj_get_event_count(widget.raw()); }

// One finger goes down at `at` and up again, one read each.
void tap(crui::application& app, crui::touch<>& panel, point at) {
  panel.press(0, at);
  read(app);
  panel.release(0);
  read(app);
}

// The pointer stays in the display when a finger is past an edge of it.
void the_pointer_stays_in_the_display(crui::application& app, crui::touch<>& panel) {
  reset();
  panel.press(0, {400, 300});
  read(app);
  check(pointer_of(panel) == point{319, 239});
  lift_all(app, panel);
  panel.press(0, {-5, -7});
  read(app);
  check(pointer_of(panel) == point{0, 0});
  lift_all(app, panel);
}

// The pressed widget goes while the finger is down on it: nothing of it is touched afterwards.
void the_pressed_widget_is_deleted(crui::application& app, crui::touch<>& panel) {
  reset();
  auto doomed = crui::screen_active().add<"obj">();
  lv_obj_set_size(doomed.raw(), 40, 40);
  lv_obj_set_pos(doomed.raw(), 260, 0);
  read(app);
  panel.press(0, {270, 10});
  read(app);
  check(pressed(doomed));
  lv_obj_delete(doomed.raw());
  write_over_what_is_free();
  read(app);
  lift_all(app, panel);
  tap(app, panel, beside);
  check(tile_clicks == 0);
}

// What the touch hangs on the pressed widget leaves it with the release, with a lost press, and with the
// touch itself.
void nothing_stays_on_the_widget(crui::application& app, crui::display& display, crui::touch<>& panel, crui::obj tile) {
  reset();
  tap(app, panel, middle(tile));  // the first press makes the list of the widget's handlers
  const std::uint32_t at_rest = handlers_of(tile);
  panel.press(0, middle(tile));
  read(app);
  check(handlers_of(tile) == at_rest + 1);
  panel.release(0);
  read(app);
  check(handlers_of(tile) == at_rest);
  lv_obj_set_press_lock(tile.raw(), false);
  panel.press(0, middle(tile));
  read(app);
  panel.move(0, beside);  // off the tile: the press is lost
  read(app);
  read(app);
  check(handlers_of(tile) == at_rest);
  lift_all(app, panel);
  lv_obj_set_press_lock(tile.raw(), true);
  {
    crui::touch other{display};
    other.press(0, middle(tile));
    read(app);
    check(handlers_of(tile) == at_rest + 1);
  }
  check(handlers_of(tile) == at_rest);
  read(app);
}

// A widget disabled under the finger is told of no release: the next press takes the handler off it.
void a_press_that_ends_unsaid(crui::application& app, crui::touch<>& panel, crui::obj tile) {
  reset();
  tap(app, panel, middle(tile));
  const std::uint32_t at_rest = handlers_of(tile);
  panel.press(0, middle(tile));
  read(app);
  lv_obj_add_state(tile.raw(), LV_STATE_DISABLED);
  panel.release(0);
  read(app);
  lv_obj_remove_state(tile.raw(), LV_STATE_DISABLED);
  tap(app, panel, beside);
  check(handlers_of(tile) == at_rest);
}

// A mouse on the pressed widget is not the panel: its release ends nothing of the finger's press, so a
// second finger still ends it. One mouse is made before the panel and one after it.
void another_pointer_ends_nothing(crui::application& app, crui::touch<>& panel, crui::pointer<>& early,
                                  crui::pointer<>& late, crui::obj tile) {
  for (crui::pointer<>* mouse : {&early, &late}) {
    reset();
    const point at = middle(tile);
    panel.press(0, at);
    read(app);
    mouse->press(at);
    read(app);
    mouse->release();
    read(app);
    const int of_the_mouse = tile_clicks;
    panel.press(1, {at.x + 20, at.y});
    read(app);
    lift_all(app, panel);
    check(tile_clicks == of_the_mouse);
  }
}

// A click that was held back and never came is not owed to the next press: that press is said to the
// widget from its start.
void the_next_press_is_heard(crui::application& app, crui::touch<>& panel, crui::obj tile) {
  reset();
  const point at = middle(tile);
  panel.press(0, at);
  read(app);
  panel.press(1, {at.x + 20, at.y});
  read(app);
  lv_obj_set_disabled(tile.raw(), true);  // a disabled widget hears no click of the release
  lift_all(app, panel);
  lv_obj_set_disabled(tile.raw(), false);
  int presses = 0;
  lv_event_dsc_t* counting = lv_obj_add_event_cb(
      tile.raw(), [](lv_event_t* e) { ++*static_cast<int*>(lv_event_get_user_data(e)); }, LV_EVENT_PRESSED, &presses);
  tap(app, panel, at);
  check(presses == 1 && tile_clicks == 1);
  lv_obj_remove_event_dsc(tile.raw(), counting);
}

// A widget that changes while one finger is down on it is still told of the second.
void a_widget_that_changes_is_still_told_of_two(crui::application& app, crui::touch<>& panel, crui::obj tile) {
  reset();
  const point at = middle(tile);
  panel.press(0, at);
  read(app);
  const std::int32_t width = lv_obj_get_width(tile.raw());
  lv_obj_set_width(tile.raw(), width + 2);  // its size and its styles change
  read(app);
  panel.press(1, {at.x + 20, at.y});
  read(app);
  lift_all(app, panel);
  check(tile_clicks == 0);
  lv_obj_set_width(tile.raw(), width);
  read(app);
}

// What a press of the panel says to a widget.
struct heard {
  int pressed = 0;
  int pressing = 0;
  int long_pressed = 0;
  int released = 0;
  int short_clicked = 0;
  int single_clicked = 0;
  int clicked = 0;
  bool held = false;  // whether it was still pressed at the last read it was held in

  static void listen(lv_event_t* e) {
    auto& self = *static_cast<heard*>(lv_event_get_user_data(e));
    switch (lv_event_get_code(e)) {
      case LV_EVENT_PRESSED: ++self.pressed; break;
      case LV_EVENT_PRESSING:
        ++self.pressing;
        self.held = lv_obj_has_state(lv_event_get_current_target_obj(e), LV_STATE_PRESSED);
        break;
      case LV_EVENT_LONG_PRESSED: ++self.long_pressed; break;
      case LV_EVENT_RELEASED: ++self.released; break;
      case LV_EVENT_SHORT_CLICKED: ++self.short_clicked; break;
      case LV_EVENT_SINGLE_CLICKED: ++self.single_clicked; break;
      case LV_EVENT_CLICKED: ++self.clicked; break;
      default: break;
    }
  }
};

// A press that two fingers took over clicks nothing in any way, and every other event still arrives: the
// widget is told of the press, of its time and of its release, and the handlers that held the clicks back
// are gone with the release or with the next press.
void a_taken_press_says_everything_but_a_click(crui::application& app, crui::touch<>& panel, crui::obj tile) {
  reset();
  heard on_tile;
  heard around;
  lv_obj_add_event_cb(tile.raw(), &heard::listen, LV_EVENT_ALL, &on_tile);
  lv_obj_t* sheet = lv_obj_get_parent(tile.raw());
  lv_obj_add_event_cb(sheet, &heard::listen, LV_EVENT_ALL, &around);
  lv_obj_set_event_bubble(tile.raw(), true);
  read(app);
  tap(app, panel, middle(tile));
  const std::uint32_t on_the_widget = handlers_of(tile);
  const std::uint32_t on_the_panel = lv_indev_get_event_count(panel.raw());
  for (int i = 0; i * read_ms < 2 * hold_ms; ++i) read(app);  // past a streak of clicks
  const point at = middle(tile);
  on_tile = {};
  around = {};
  panel.press(0, at);
  read(app);
  panel.press(1, {at.x + 30, at.y});
  read(app);
  const int pressing = on_tile.pressing;
  check(!on_tile.held);  // the widget's own handler sees it no longer pressed, at once
  read(app);
  check(on_tile.pressing == pressing + 1);
  lift_all(app, panel);
  check(on_tile.pressed == 1 && on_tile.released == 1);
  check(on_tile.short_clicked == 0 && on_tile.single_clicked == 0 && on_tile.clicked == 0);
  check(around.single_clicked == 0);
  check(lv_indev_get_event_count(panel.raw()) == on_the_panel);

  // Held for long: LVGL sends no short click and no single click, so the next press takes the handler off.
  for (int i = 0; i * read_ms < 2 * hold_ms; ++i) read(app);
  on_tile = {};
  panel.press(0, at);
  read(app);
  panel.press(1, {at.x + 30, at.y});
  for (int i = 0; i * read_ms < 2 * hold_ms; ++i) read(app);
  check(on_tile.long_pressed == 1);
  lift_all(app, panel);
  check(on_tile.released == 1 && on_tile.clicked == 0);
  check(lv_indev_get_event_count(panel.raw()) == on_the_panel);
  on_tile = {};
  around = {};
  tap(app, panel, at);
  check(on_tile.pressed == 1 && around.pressed == 1);
  check(on_tile.short_clicked == 1 && on_tile.single_clicked == 1 && on_tile.clicked == 1);
  check(handlers_of(tile) == on_the_widget && lv_indev_get_event_count(panel.raw()) == on_the_panel);
  lv_obj_remove_event_cb_with_user_data(tile.raw(), &heard::listen, &on_tile);
  lv_obj_remove_event_cb_with_user_data(sheet, &heard::listen, &around);
  lv_obj_set_event_bubble(tile.raw(), false);
}

// Asked twice for one press, the click is held back by one handler on each side.
void asked_twice_holds_back_once(crui::touch<>& panel, crui::obj tile) {
  lv_obj_t* button = tile.raw();
  const std::uint32_t on_the_widget = handlers_of(tile);
  const std::uint32_t on_the_panel = lv_indev_get_event_count(panel.raw());
  crui::detail::hold_back_the_click(panel.raw(), button);
  crui::detail::hold_back_the_click(panel.raw(), button);
  check(handlers_of(tile) == on_the_widget + 1);
  check(lv_indev_get_event_count(panel.raw()) == on_the_panel + 1);
  lv_indev_remove_event_cb_with_user_data(panel.raw(), &crui::detail::eat_click_cb, nullptr);
  lv_obj_remove_event_cb_with_user_data(button, &crui::detail::eat_streak_cb, nullptr);
}

// A picture that is the newest already is no sample, so it takes no place in the queue; a new one is read
// at the next step.
void the_same_picture_is_no_sample(crui::application& app, crui::display& display) {
  reset();
  crui::touch<2> small{display};
  check(small.press(0, {30, 30}) && small.press(0, {30, 30}) && small.press(0, {30, 30}));
  check(small.press(1, {90, 90}));
  read(app);
  small.release(0);
  small.release(1);
  read(app);
  check(small.press(0, {40, 40}));
  app.advance(1 * ms);
  app.step();
  check(lv_indev_get_state(small.raw()) == LV_INDEV_STATE_PRESSED);
  small.release(0);
  read(app);
}

// A device with no read function is no touch, whatever it keeps.
void a_device_with_no_read_is_no_touch() {
  lv_indev_t* bare = lv_indev_create();
  int kept = 0;
  lv_indev_set_driver_data(bare, &kept);
  check(crui::detail::touch_of(bare) == nullptr);
  lv_indev_delete(bare);
}

// Two feeds are one when they lead to one touch.
void feeds_compare_by_their_touch(crui::display& display) {
  crui::touch first{display};
  crui::touch second{display};
  const crui::touch_feed one = first.handle();
  const crui::touch_feed other = second.handle();
  check(one == first.handle() && !(one == other) && !(other == one));
}

// A feed that leads to no touch must not be fed.
int violation(std::string_view which) {
  const crui::touch_feed nothing;
  bool said = false;
  if (which == "feed_of_nothing") said = nothing(0, {1, 1}, crui::contact::pressed);
  if (which == "report_of_nothing") said = nothing.seen({});
  std::printf("no contract violation: %d\n", said ? 1 : 0);
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2) return violation(argv[1]);
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  crui::pointer early{display};
  crui::touch panel{display};
  crui::pointer mouse{display};
  read(app);  // the layout: the widgets get their places
  const crui::obj tile = root->get<"tile">();

  lvgl_sees_one_pointer_that_never_jumps(app, panel);
  one_finger_taps(app, panel, tile);
  a_second_finger_is_no_tap(app, panel, tile);
  two_fingers_at_once_are_no_tap(app, panel, tile);
  a_second_finger_ends_a_hold(app, panel, tile);
  a_report_keeps_its_fingers(app, panel);
  a_host_numbers_its_fingers(app, panel);
  only_two_fingers(app, panel);
  a_pointer_is_no_touch(mouse);
  a_full_queue_keeps_landings_and_lifts(app, display);
  a_platform_feeds_a_touch(app, display, tile);
  the_pointer_stays_in_the_display(app, panel);
  the_pressed_widget_is_deleted(app, panel);
  nothing_stays_on_the_widget(app, display, panel, tile);
  a_press_that_ends_unsaid(app, panel, tile);
  another_pointer_ends_nothing(app, panel, early, mouse, tile);
  a_taken_press_says_everything_but_a_click(app, panel, tile);
  asked_twice_holds_back_once(panel, tile);
  the_same_picture_is_no_sample(app, display);
  a_device_with_no_read_is_no_touch();
  feeds_compare_by_their_touch(display);
  the_next_press_is_heard(app, panel, tile);
  a_widget_that_changes_is_still_told_of_two(app, panel, tile);

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
