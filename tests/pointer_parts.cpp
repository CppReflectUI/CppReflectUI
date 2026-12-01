// The parts of lv/pointer.hpp a program rarely sees: the defaults of the gestures (LVGL's own), the clamp of a
// threshold to LVGL's 8 bits, the merge of moves in the queue, a feed and a feeder, LVGL's long press time, and
// the deduced pointers. Run with a case's name, it breaks a precondition.
#include <lv/lv.hpp>
#include <lv/pointer.hpp>

#include "check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <utility>

namespace {

constinit lv::frame<160, 120> frame;

// The defaults are LVGL's.
constexpr lv::gesture_limits defaults{};
static_assert(defaults.swipe_distance.raw() == LV_INDEV_DEF_GESTURE_LIMIT);
static_assert(defaults.swipe_speed.raw() == LV_INDEV_DEF_GESTURE_MIN_VELOCITY);
static_assert(defaults.scroll_limit.raw() == LV_INDEV_DEF_SCROLL_LIMIT);
static_assert(defaults.long_press.ms == LV_INDEV_DEF_LONG_PRESS_TIME);

// Gesture settings have all four members.
struct no_distance {
  lv::length swipe_speed, scroll_limit;
  lv::duration long_press;
};
struct no_speed {
  lv::length swipe_distance, scroll_limit;
  lv::duration long_press;
};
struct no_scroll {
  lv::length swipe_distance, swipe_speed;
  lv::duration long_press;
};
struct no_long_press {
  lv::length swipe_distance, swipe_speed, scroll_limit;
};
static_assert(!lv::gesture_settings<no_distance> && !lv::gesture_settings<no_speed>);
static_assert(!lv::gesture_settings<no_scroll> && !lv::gesture_settings<no_long_press>);

// A sample starts released, and two samples are equal when where and whether are.
static_assert(lv::pointer_sample{}.state == lv::released);
static_assert(lv::pointer_sample{{1, 2}, lv::pressed} == lv::pointer_sample{{1, 2}, lv::pressed});
static_assert(lv::pointer_sample{{1, 2}, lv::pressed} != lv::pointer_sample{{1, 2}, lv::released});
static_assert(lv::pointer_sample{{1, 2}, lv::pressed} != lv::pointer_sample{{1, 3}, lv::pressed});

// A move merges into the sample before it; a press or a release never does.
constexpr bool merges(lv::pointer_sample last, lv::pointer_sample next) {
  return lv::detail::merge_pointer_moves::merge(last, next);
}
static_assert(merges({{0, 0}, lv::pressed}, {{5, 5}, lv::pressed}));
static_assert(!merges({{0, 0}, lv::pressed}, {{5, 5}, lv::released}));
static_assert(!merges({{0, 0}, lv::released}, {{5, 5}, lv::pressed}));

// A threshold in whole pixels, as LVGL's 8 bits hold it.
struct clamp : lv::detail::pointer_device {
  using pointer_device::whole_pixels;
};

// A platform object that feeds a pointer, and what it was told.
struct window {
  lv::pointer_feed feed{};
  int attached = 0, detached = 0;
  void attach(lv::pointer_feed f) {
    feed = f;
    ++attached;
  }
  void detach(lv::pointer_feed f) {
    if (f == feed) ++detached;
  }
};
static_assert(lv::pointer_feeder<window>);

// The deduced pointers of a feeder and of a design's limits.
static_assert(std::is_same_v<decltype(lv::pointer{std::declval<lv::display&>(), std::declval<window&>()}), lv::pointer<>>);
static_assert(std::is_same_v<decltype(lv::pointer{std::declval<lv::display&>(), lv::gesture_limits{}}), lv::pointer<>>);
static_assert(std::is_same_v<decltype(lv::pointer{std::declval<lv::display&>(), std::declval<window&>(), lv::gesture_limits{}}),
                             lv::pointer<>>);

int long_presses = 0;
void long_pressed(lv_event_t*) { ++long_presses; }

void step(lv::application& app, int ms) {
  for (int i = 0; i < ms / 10; ++i) {
    lv_tick_inc(10);
    app.step();
  }
}

int broken(const char* name) {
  if (std::strcmp(name, "feed_of_nothing") == 0) {
    const lv::pointer_feed nothing{};
    std::printf("no contract violation: %d\n", nothing({1, 1}, lv::pressed) ? 1 : 0);
    return 0;
  }
  std::printf("usage: pointer_parts feed_of_nothing\n");
  return 2;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2) return broken(argv[1]);
  lv::application app;
  lv::display display{app, frame};

  check(clamp::whole_pixels(lv::length::px(-3)) == 0);
  check(clamp::whole_pixels(lv::length::px(-1)) == 0);
  check(clamp::whole_pixels(lv::length::px(0)) == 0);
  check(clamp::whole_pixels(lv::length::px(1)) == 1);
  check(clamp::whole_pixels(lv::length::px(255)) == 255);
  check(clamp::whole_pixels(lv::length::px(256)) == 255);

  // A feed leads to the pointer that made it; one made empty leads nowhere.
  check(!lv::pointer_feed{});
  {
    window w;
    {
      lv::pointer mouse{display, w, lv::gesture_limits{.long_press = lv::duration{100}}};
      check(w.attached == 1 && w.detached == 0 && static_cast<bool>(w.feed) && w.feed == mouse.handle());
      check(!(w.feed == lv::pointer_feed{}) && !(lv::pointer_feed{} == w.feed));
      check(w.feed({10, 10}, lv::pressed));

      // The design's long press, 100 ms instead of LVGL's 400.
      lv_obj_t* box = lv_obj_create(display.screen().raw());
      lv_obj_set_size(box, 160, 120);
      lv_obj_add_event_cb(box, &long_pressed, LV_EVENT_LONG_PRESSED, nullptr);
      step(app, 30);
      check(w.feed({10, 10}, lv::pressed));
      step(app, 200);
      check(long_presses == 1);
      check(w.feed({10, 10}, lv::released));
      step(app, 30);
      lv_obj_delete(box);
    }
    check(w.attached == 1 && w.detached == 1);  // the pointer told its feeder with its own handle
  }

  // The design's scroll limit: a drag of 30 pixels scrolls with a limit of 10, not with one of 60.
  for (const auto limit : {60, 10}) {
    lv::pointer mouse{display, lv::gesture_limits{.scroll_limit = lv::length::px(limit)}};
    lv_obj_t* box = lv_obj_create(display.screen().raw());
    lv_obj_set_size(box, 160, 120);
    lv_obj_t* tall = lv_obj_create(box);
    lv_obj_set_size(tall, 100, 400);
    step(app, 30);
    mouse.press({80, 100});
    step(app, 40);
    for (int i = 0; i < 6; ++i) {
      mouse.move({80, 100 - 5 * (i + 1)});
      step(app, 40);
    }
    const bool scrolled = lv_obj_get_scroll_y(box) > 0;
    mouse.release();
    step(app, 40);
    check(scrolled == (limit == 10));
    lv_obj_delete(box);
  }

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
