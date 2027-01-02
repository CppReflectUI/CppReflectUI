// editor-check: skip, the test reads how many pages are on their way, an internal that the stubs do not declare
// crui::settled: a scenario's wait for a display that shows what its program has built. The display is as a
// board's: its panel takes whole frames and shows sliding pages as pictures by itself, and a test reads the last
// whole frame the panel was handed, which is the frame from before a slide while the pages slide.

#include <crui/crui.hpp>
#include <crui/pointer.hpp>
#include <crui/scenario.hpp>
#include <crui/shown.hpp>

#include "check.hpp"
#include "full_heap.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace crui::units;

constexpr std::int32_t width = 200;
constexpr std::int32_t height = 100;
constexpr std::int32_t band_lines = 20;
constexpr int slide_ms = 200;
// The events of its display that a wait hears, each with a handler of its own.
constexpr std::uint32_t heard_events = 4;
// More of LVGL's heap than a wait takes for its handlers and its timer.
constexpr std::size_t most_room_of_a_wait = 1024;
constexpr int step_ms = 10;
// A switch waits for the next refresh and LVGL moves an animation once in each of its periods, so a slide ends
// later than its time: twice the time is past it.
constexpr int steps_past_a_slide = 2 * slide_ms / step_ms;
constexpr int steps_into_a_slide = slide_ms / step_ms / 2;
// LVGL looks at a display once in each period of its refresh: twice the period is past one refresh.
constexpr int steps_past_a_refresh = 2 * LV_DEF_REFR_PERIOD / step_ms;
// How long a scenario written for a fast device sleeps after it changed the page: past the slide there.
constexpr int fixed_wait_ms = slide_ms + 5 * step_ms;
// The costs a device may have for a change of the pages, from none to more than the slide itself.
constexpr int most_cost_ms = 2 * slide_ms;

enum class step { one, two, three };
constinit crui::state<step> current{step::one};

constexpr lv_color_t red{.blue = 40, .green = 40, .red = 220};
constexpr lv_color_t green{.blue = 40, .green = 200, .red = 40};
constexpr lv_color_t blue{.blue = 220, .green = 40, .red = 40};

// A tap on a page brings the second one.
void go_on() { current = step::two; }

template <const lv_color_t& Color>
constexpr auto page_of_color(const char* text) {
  return crui::column({.size = {width * px, height * px},
                       .style = {.bg_color = crui::raw(Color), .bg_opa = crui::raw(crui::opa::cover)},
                       .on_clicked = &go_on},
                      crui::label({.text = text, .style = crui::contrast_unchecked<"the test tells the pages apart by these colors">}));
}
constexpr auto page_one = page_of_color<red>("one");
constexpr auto page_two = page_of_color<green>("two");
constexpr auto page_three = page_of_color<blue>("three");

// What a device needs to bring a page to the front, as time that passes while the page is made: its slide
// starts that much later.
constinit int cost_ms = 0;
template <const auto& Page>
void a_device_takes_time(crui::held<Page>) {
  lv_tick_inc(static_cast<std::uint32_t>(cost_ms));
}

constexpr auto from_right = crui::transition({.x = {width * px, 0 * px}}, slide_ms * ms);
constexpr auto to_left = crui::transition({.x = {0 * px, -width * px}}, slide_ms * ms);
constexpr auto from_left = crui::transition({.x = {-width * px, 0 * px}}, slide_ms * ms);
constexpr auto to_right = crui::transition({.x = {0 * px, width * px}}, slide_ms * ms);

constexpr auto pages = crui::group(
    {.size = {width * px, height * px}},
    crui::shown(current, {.enter = from_right, .leave = to_left, .enter_back = from_left, .leave_back = to_right},
                crui::is<step::one>(page_one, {.on_front = &a_device_takes_time<page_one>}),
                crui::is<step::two>(page_two, {.on_front = &a_device_takes_time<page_two>}),
                crui::is<step::three>(page_three, {.on_front = &a_device_takes_time<page_three>})));

// A panel as a board's: it shows the pictures of sliding pages itself, and keeps the last whole frame it was
// handed, which is what a test on a board reads as the picture of the screen. The frame is the display's own
// memory (`frames` below), which is static and outlives every read.
struct board_panel {
  std::span<const std::byte> last{};
  std::size_t stride = 0;

  void operator()(crui::area, std::span<const std::byte>) {}
  void operator()(crui::drawn_lines lines) { last = lines.frame, stride = lines.stride; }
  void operator()(std::span<const crui::placed_picture>) {}

  // Two bytes from the middle of the frame: the color of the page that it shows.
  unsigned middle() const {
    const std::size_t at = stride * (static_cast<std::size_t>(height) / 2) + stride / 2;
    return std::to_integer<unsigned>(last[at]) << 8 | std::to_integer<unsigned>(last[at + 1]);
  }
};

using drawn_in = crui::band<width, height, band_lines>;
constinit drawn_in band;
constinit crui::kept_frames_for<drawn_in> frames;
crui::pictures<width, height, 2> room;

void run(crui::application& app, int steps) {
  for (int i = 0; i < steps; ++i) app.advance(step_ms * ms), app.step();
}

// What a task saw: the frame a fixed wait would have compared, the frame after the wait for a settled display,
// and what that wait answered.
struct looks {
  unsigned after_the_sleep = 0;
  unsigned settled = 0;
  bool came_to_rest = false;
  bool done = false;
};

crui::task<> a_scenario_looks(const crui::display& on, const board_panel& panel, looks& seen) {
  co_await crui::sleep(fixed_wait_ms * ms);
  seen.after_the_sleep = panel.middle();
  seen.came_to_rest = co_await crui::settled(on);
  seen.settled = panel.middle();
  seen.done = true;
}

// The frame a wait ends with, and its answer.
crui::task<> a_wait_looks(const crui::display& on, const board_panel& shows, looks& saw) {
  saw.came_to_rest = co_await crui::settled(on);
  saw.settled = shows.middle();
  saw.done = true;
}

crui::task<> a_wait_answers(const crui::display& on, std::optional<bool>& said, crui::duration at_most) {
  said = co_await crui::settled(on, at_most);
}

// The color of each page as the panel's whole frame holds it.
struct colors {
  unsigned one = 0;
  unsigned two = 0;
};

colors the_colors(crui::application& app, const board_panel& panel) {
  colors c;
  current = step::one, run(app, steps_past_a_slide);
  c.one = panel.middle();
  current = step::two, run(app, steps_past_a_slide);
  c.two = panel.middle();
  current = step::one, run(app, steps_past_a_slide);
  return c;
}

// A scenario as a program's test writes it: the finger, a sleep for what LVGL and the program time themselves,
// then the wait for the page, however long the device takes to bring it.
constexpr crui::point on_the_page{width / 2, height / 2};
constexpr crui::duration a_tap_is_read = 2 * step_ms * ms;

//! [settled]
crui::task<> a_tap_brings_the_next_page(crui::scenario& s, const crui::display& screen, crui::pointer<>& finger) {
  s.step("Tap the page");
  co_await crui::tap(finger, on_the_page);
  co_await crui::sleep(a_tap_is_read);
  s.expect("The screen comes to rest", co_await crui::settled(screen));
  s.expect("It shows the second page", static_cast<bool>(crui::widget_with_text(screen, "two")));
  s.done();
}
//! [settled]

std::vector<std::string> lines;
void keep(std::string_view line) { lines.emplace_back(line); }

void a_scenario_waits_for_the_page_a_tap_brings(crui::application& app, const crui::display& display, crui::pointer<>& finger,
                                                const board_panel& panel) {
  constexpr int most_steps = 200;
  const colors c = the_colors(app, panel);
  cost_ms = slide_ms;  // a device that needs as long as the slide to bring the page
  crui::scenario s{"a tap", &keep};
  check(crui::spawn(a_tap_brings_the_next_page(s, display, finger)));
  check(crui::play(app, s, step_ms * ms, most_steps));
  check(s.succeeded() && s.passed() == 2);
  check(panel.middle() == c.two);
  cost_ms = 0;
  current = step::one, run(app, steps_past_a_slide);
}

// A display with nothing to do is settled at the program's next step, and shows what it showed.
void a_display_at_rest_is_settled_at_the_next_step(crui::application& app, const crui::display& display, const board_panel& panel) {
  run(app, steps_past_a_slide);
  const unsigned before = panel.middle();
  bool answered = false;
  check(crui::spawn([](const crui::display& on, bool& said) -> crui::task<> { said = co_await crui::settled(on); }(display, answered)));
  check(!answered);
  run(app, 1);
  check(answered && panel.middle() == before);
}

// The trap of a fixed wait: a scenario changes the page, sleeps past the slide and compares the screen. On a
// device that needs time to bring the page, the slide has not ended then, or has ended with its whole frame not
// drawn yet, and the panel's last whole frame is the page from before. The wait for a settled display ends with
// the frame of the new page, whatever the device needs.
void the_wait_ends_with_the_frame_of_the_new_page(crui::application& app, const crui::display& display, const board_panel& panel) {
  const colors c = the_colors(app, panel);
  check(c.one != c.two);
  int stale_after_the_sleep = 0;
  for (cost_ms = 0; cost_ms <= most_cost_ms; cost_ms += step_ms) {
    looks seen;
    current = step::two;
    check(crui::spawn(a_scenario_looks(display, panel, seen)));
    run(app, (fixed_wait_ms + cost_ms) / step_ms + steps_past_a_slide);
    check(seen.done && seen.came_to_rest && seen.settled == c.two);
    check(crui::detail::pages_moving() == 0);
    if (seen.after_the_sleep == c.one) ++stale_after_the_sleep;
    const int cost = cost_ms;
    cost_ms = 0;
    current = step::one, run(app, steps_past_a_slide);
    cost_ms = cost;
  }
  cost_ms = 0;
  // Without the wait the test above would compare the old page for these devices: the trap is real here.
  check(stale_after_the_sleep > 0);
}

// A display that does not settle in the time given ends the wait with false, and the wait leaves nothing on the
// display: the handler that heard its refreshes is gone.
void a_wait_gives_up_after_its_time(crui::application& app, const crui::display& display) {
  constexpr int steps_of_the_limit = steps_into_a_slide / 2;
  run(app, steps_past_a_slide);
  const std::uint32_t handlers = lv_display_get_event_count(display.raw());
  std::optional<bool> answer;
  current = step::two;
  check(crui::spawn([](const crui::display& on, std::optional<bool>& said) -> crui::task<> {
    said = co_await crui::settled(on, (steps_of_the_limit * step_ms) * ms);
  }(display, answer)));
  check(!answer && lv_display_get_event_count(display.raw()) == handlers + heard_events);
  run(app, steps_of_the_limit - 1);
  check(!answer);
  run(app, 1);  // the time given has passed, to the step
  check(answer && !*answer);
  check(lv_display_get_event_count(display.raw()) == handlers);
  run(app, steps_past_a_slide);
  current = step::one, run(app, steps_past_a_slide);
}

// A wait that ends with its owner before the display has settled leaves nothing on the display either: the
// handler that heard its refreshes goes with the task, and no answer is written afterwards.
void a_wait_that_ends_with_its_owner_leaves_nothing(crui::application& app, const crui::display& display) {
  run(app, steps_past_a_slide);
  const std::uint32_t handlers = lv_display_get_event_count(display.raw());
  auto owner = crui::obj::create(crui::obj{lv_display_get_layer_top(display.raw())});
  std::optional<bool> answer;
  current = step::two;
  check(crui::spawn([](const crui::display& on, std::optional<bool>& said) -> crui::task<> {
    said = co_await crui::settled(on);
  }(display, answer), owner));
  check(!answer && lv_display_get_event_count(display.raw()) == handlers + heard_events);
  lv_obj_delete(owner.raw());  // the task ends with its owner, in the middle of its wait
  check(!answer && lv_display_get_event_count(display.raw()) == handlers);
  run(app, steps_past_a_slide);
  check(!answer && lv_display_get_event_count(display.raw()) == handlers);
  current = step::one, run(app, steps_past_a_slide);
}

// Changes of the page at any moment of a slide: pages turn round and are cut, and each animation that LVGL ends
// is counted off. At rest no page moves, and the count never falls below none.
void pages_that_turn_round_are_counted_off(crui::application& app, const crui::display& display) {
  constexpr int rounds = 200;
  constexpr unsigned multiplier = 1664525U;  // the linear congruential generator of Numerical Recipes
  constexpr unsigned increment = 1013904223U;
  constexpr int high_bits = 16;
  unsigned random = 1;
  const auto next = [&random](unsigned below) {
    random = random * multiplier + increment;
    return (random >> high_bits) % below;
  };
  constexpr step every[] = {step::one, step::two, step::three};
  for (int round = 0; round < rounds; ++round) {
    current = every[next(std::size(every))];
    run(app, static_cast<int>(next(static_cast<unsigned>(steps_past_a_slide))));
    check(crui::detail::pages_moving() >= 0);
  }
  bool answered = false;
  check(crui::spawn([](const crui::display& on, bool& said) -> crui::task<> { said = co_await crui::settled(on); }(display, answered)));
  run(app, steps_past_a_slide);
  check(answered && crui::detail::pages_moving() == 0);
  current = step::one, run(app, steps_past_a_slide);
}

// A change of the page that is asked for while the display refreshes, after the waiting work of that refresh
// ran: it waits for the next refresh. No page moves yet when this refresh ends, and the display has not settled.
constinit bool asks_in_the_refresh = false;
void ask_for_page_two(lv_event_t*) {
  if (std::exchange(asks_in_the_refresh, false)) current = step::two;
}

void work_that_waits_is_not_settled(crui::application& app, const crui::display& display, const board_panel& panel) {
  const colors c = the_colors(app, panel);
  [[maybe_unused]] const auto* asks = lv_display_add_event_cb(display.raw(), &ask_for_page_two, LV_EVENT_REFR_START, nullptr);
  asks_in_the_refresh = true;
  lv_obj_invalidate(lv_display_get_screen_active(display.raw()));  // something to draw: the wait does not end at once
  looks seen;
  check(crui::spawn(a_wait_looks(display, panel, seen)));
  check(!seen.done);
  run(app, steps_past_a_slide);
  check(seen.done && seen.came_to_rest && seen.settled == c.two);
  lv_display_remove_event_cb_with_user_data(display.raw(), &ask_for_page_two, nullptr);
  current = step::one, run(app, steps_past_a_slide);
}

// A wait asked for from inside a refresh, as by a task that a page's own hook wakes: the refresh's timer is
// paused then, and what is marked is not drawn yet. The wait ends with the frame of that refresh, not before.
struct asked_in_a_refresh {
  const crui::display& on;
  const board_panel& shows;
  looks seen{};
  bool asks = true;
};

void ask_for_a_wait(lv_event_t* e) {
  auto& asked = *static_cast<asked_in_a_refresh*>(lv_event_get_user_data(e));
  if (std::exchange(asked.asks, false)) check(crui::spawn(a_wait_looks(asked.on, asked.shows, asked.seen)));
}

void a_wait_asked_in_a_refresh_ends_with_its_frame(crui::application& app, const crui::display& display, const board_panel& panel) {
  const colors c = the_colors(app, panel);
  auto label = crui::widget_with_text(display, "one");
  if (!label) return check(false);
  lv_obj_t* page = lv_obj_get_parent(label.raw());
  asked_in_a_refresh asked{display, panel};
  [[maybe_unused]] const auto* asks = lv_display_add_event_cb(display.raw(), &ask_for_a_wait, LV_EVENT_REFR_START, &asked);
  lv_obj_set_style_bg_color(page, blue, LV_PART_MAIN);  // another color, drawn by the refresh that is to come
  run(app, steps_past_a_refresh);
  check(asked.seen.done && asked.seen.came_to_rest && asked.seen.settled != c.one);
  lv_display_remove_event_cb_with_user_data(display.raw(), &ask_for_a_wait, &asked);
  lv_obj_remove_local_style_prop(page, LV_STYLE_BG_COLOR, LV_PART_MAIN);
  run(app, steps_past_a_refresh);
}

// A handler that hears the end of a refresh after the wait did, and changes the page then: what the wait heard is
// from before that change, and it waits for the change.
void a_change_after_the_heard_refresh_is_waited_for(crui::application& app, const crui::display& display, const board_panel& panel) {
  const colors c = the_colors(app, panel);
  lv_obj_invalidate(lv_display_get_screen_active(display.raw()));  // something to draw, so a refresh ends
  looks seen;
  check(crui::spawn(a_wait_looks(display, panel, seen)));
  [[maybe_unused]] const auto* asks = lv_display_add_event_cb(display.raw(), &ask_for_page_two, LV_EVENT_REFR_READY, nullptr);
  asks_in_the_refresh = true;
  run(app, steps_past_a_slide);
  check(seen.done && seen.came_to_rest && seen.settled == c.two);
  lv_display_remove_event_cb_with_user_data(display.raw(), &ask_for_page_two, nullptr);
  current = step::one, run(app, steps_past_a_slide);
}

// A change that marks the display to be drawn again without a change of the pages, made when a refresh has ended:
// a style of the page, a widget that appears over it, or a style on a display that draws whole frames. The wait waits for the frame that shows it, whether the
// handler that makes it hears the refresh after the wait or before.
struct change_after_a_refresh {
  void (*make)(lv_obj_t* page);
  lv_obj_t* page;
  bool due = false;
};

void make_it_once(lv_event_t* e) {
  auto& change = *static_cast<change_after_a_refresh*>(lv_event_get_user_data(e));
  if (std::exchange(change.due, false)) change.make(change.page);
}

void paint_the_page(lv_obj_t* page) { lv_obj_set_style_bg_color(page, blue, LV_PART_MAIN); }

void put_a_widget_over(lv_obj_t* page) {
  lv_obj_t* cover = lv_obj_create(lv_obj_get_parent(page));
  lv_obj_set_size(cover, width, height);
  lv_obj_set_style_bg_color(cover, blue, LV_PART_MAIN);
}

// A display that draws whole frames asks for one with another event than a display that draws areas does.
void paint_as_a_display_of_whole_frames(lv_obj_t* page) {
  lv_display_t* d = lv_obj_get_display(page);
  lv_display_set_render_mode(d, LV_DISPLAY_RENDER_MODE_FULL);
  paint_the_page(page);
  lv_display_set_render_mode(d, LV_DISPLAY_RENDER_MODE_PARTIAL);
}

void a_change_drawn_after_the_heard_refresh_is_waited_for(crui::application& app, const crui::display& display,
                                                          const board_panel& panel) {
  const colors c = the_colors(app, panel);
  auto label = crui::widget_with_text(display, "one");
  if (!label) return check(false);
  lv_obj_t* page = lv_obj_get_parent(label.raw());
  for (const auto make : {&paint_the_page, &put_a_widget_over, &paint_as_a_display_of_whole_frames}) {
    for (const bool hears_first : {false, true}) {
      change_after_a_refresh change{make, page};
      looks seen;
      const auto listen = [&] { lv_display_add_event_cb(display.raw(), &make_it_once, LV_EVENT_REFR_READY, &change); };
      lv_obj_invalidate(lv_display_get_screen_active(display.raw()));  // something to draw, so a refresh ends
      if (hears_first) listen();
      check(crui::spawn(a_wait_looks(display, panel, seen)));
      if (!hears_first) listen();
      change.due = true;
      run(app, steps_past_a_slide);
      check(seen.done && seen.came_to_rest && seen.settled != c.one);
      lv_display_remove_event_cb_with_user_data(display.raw(), &make_it_once, &change);
      lv_obj_remove_local_style_prop(page, LV_STYLE_BG_COLOR, LV_PART_MAIN);
      lv_obj_t* holder = lv_obj_get_parent(page);
      if (make == &put_a_widget_over) lv_obj_delete(lv_obj_get_child(holder, -1));
      run(app, steps_past_a_refresh);
    }
  }
}

// An animation that never ends asks for a redraw after every frame, before the wait looks again: the wait ends all
// the same, once the display has drawn twice.
void fade(void* widget, std::int32_t opacity) {
  lv_obj_set_style_bg_opa(static_cast<lv_obj_t*>(widget), static_cast<lv_opa_t>(opacity), LV_PART_MAIN);
}

void an_animation_that_never_ends_lets_the_wait_end(crui::application& app, const crui::display& display) {
  run(app, steps_past_a_slide);
  lv_obj_t* moving = lv_obj_create(lv_display_get_layer_top(display.raw()));
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, moving);
  lv_anim_set_exec_cb(&a, &fade);
  lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
  lv_anim_set_duration(&a, slide_ms);
  lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
  lv_anim_start(&a);
  run(app, steps_past_a_refresh);
  std::optional<bool> answer;
  check(crui::spawn(a_wait_answers(display, answer, crui::settles_within)));
  run(app, 2 * steps_past_a_refresh);
  check(answer && *answer);
  lv_obj_delete(moving);
  run(app, steps_past_a_slide);
}

// The refreshes of before a slide do not count for what is asked for after it: a page painted at the end of the
// first refresh of the new page is waited for.
struct page_painted_at_its_first_refresh {
  const crui::display& on;
  int stage = 0;
};

void ask_for_page_two_and_paint_it(lv_event_t* e) {
  auto& painted = *static_cast<page_painted_at_its_first_refresh*>(lv_event_get_user_data(e));
  if (painted.stage == 0) {
    current = step::two, ++painted.stage;
  } else if (painted.stage == 1 && crui::detail::pages_moving() == 0 && crui::detail::deferred().empty()) {
    auto label = crui::widget_with_text(painted.on, "two");
    check(static_cast<bool>(label));
    if (label) paint_the_page(lv_obj_get_parent(label.raw()));
    ++painted.stage;
  }
}

void a_change_after_the_first_refresh_of_a_new_page_is_waited_for(crui::application& app, const crui::display& display,
                                                                  const board_panel& panel) {
  const colors c = the_colors(app, panel);
  page_painted_at_its_first_refresh painted{display};
  lv_obj_invalidate(lv_display_get_screen_active(display.raw()));  // something to draw, so a refresh ends
  looks seen;
  check(crui::spawn(a_wait_looks(display, panel, seen)));
  lv_display_add_event_cb(display.raw(), &ask_for_page_two_and_paint_it, LV_EVENT_REFR_READY, &painted);
  run(app, steps_past_a_slide);
  check(painted.stage == 2 && seen.done && seen.came_to_rest && seen.settled != c.two && seen.settled != c.one);
  lv_display_remove_event_cb_with_user_data(display.raw(), &ask_for_page_two_and_paint_it, &painted);
  current = step::one, run(app, steps_past_a_slide);
}

// A display with nothing to draw says when it settled by the time of the step that saw it: one long step past the
// limit is too late.
void a_display_at_rest_seen_too_late_has_not_settled(crui::application& app, const crui::display& display) {
  run(app, steps_past_a_slide);
  std::optional<bool> answer;
  check(crui::spawn(a_wait_answers(display, answer, slide_ms * ms)));
  app.advance((slide_ms + step_ms) * ms), app.step();
  check(answer && !*answer);
}

// A wait that LVGL has only `spare` bytes for from its first line on.
crui::task<> a_wait_with_room(const crui::display& on, std::size_t spare, std::optional<bool>& said) {
  const crui::task<bool> wait = crui::settled(on);
  const full_heap heap{spare};
  said = co_await wait;
}

// A wait that LVGL has no memory to hear the display with says so: it never goes on with some of its handlers.
void a_wait_that_cannot_hear_its_display_gives_up(crui::application& app, const crui::display& display) {
  run(app, steps_past_a_slide);
  const std::uint32_t handlers = lv_display_get_event_count(display.raw());
  int gave_up = 0;
  int waited = 0;
  for (std::size_t spare = 0; spare <= most_room_of_a_wait; spare += sizeof(void*)) {
    std::optional<bool> answer;
    check(crui::spawn(a_wait_with_room(display, spare, answer)));
    const bool hears = lv_display_get_event_count(display.raw()) == handlers + heard_events;
    check(hears || (answer && !*answer));
    run(app, 2);
    check(answer.has_value() && lv_display_get_event_count(display.raw()) == handlers);
    if (answer) (*answer ? waited : gave_up) += 1;
  }
  check(waited > 0 && gave_up > 0);
}

// The refresh that settles a display counts when it ends within the time the wait was given, to the tick: one
// that ends a tick later is too late, and the wait says so.
constinit std::uint32_t a_frame_ends_at = 0;  // the tick, 0 for a frame that takes no time
void take_long_over_a_frame(lv_event_t*) {
  if (const std::uint32_t end = std::exchange(a_frame_ends_at, 0U); end != 0) lv_tick_inc(end - lv_tick_get());
}

void a_frame_counts_when_it_ends_within_the_time(crui::application& app, const crui::display& display) {
  run(app, steps_past_a_slide);
  [[maybe_unused]] const auto* slow = lv_display_add_event_cb(display.raw(), &take_long_over_a_frame, LV_EVENT_REFR_START, nullptr);
  for (const std::uint32_t late_by : {0U, 1U}) {
    a_frame_ends_at = lv_tick_get() + slide_ms + late_by;
    lv_obj_invalidate(lv_display_get_screen_active(display.raw()));
    std::optional<bool> answer;
    check(crui::spawn(a_wait_answers(display, answer, slide_ms * ms)));
    run(app, steps_past_a_refresh);
    check(answer && *answer == (late_by == 0));
  }
  lv_display_remove_event_cb_with_user_data(display.raw(), &take_long_over_a_frame, nullptr);
}

// Without memory for the timer of its next step a wait cannot wait on: it says so, and does not ask again at once
// and for ever. The refresh is held, so that nothing is drawn while there is no memory.
void a_wait_with_no_memory_for_its_next_step_gives_up(crui::application& app, const crui::display& display) {
  run(app, steps_past_a_slide);
  current = step::two;  // a change that waits for the refresh, which does not come
  lv_timer_pause(lv_display_get_refr_timer(display.raw()));
  std::optional<bool> answer;
  check(crui::spawn(a_wait_answers(display, answer, crui::settles_within)));  // asked while there is memory
  {
    full_heap heap{0};
    run(app, 1);
    check(answer && !*answer);
    full_heap again{0};  // the wait that ended gave its memory back
    const crui::task<bool> unmade = crui::settled(display);  // no memory for the frame: empty, and not awaited
    check(!unmade);
  }
  lv_timer_resume(lv_display_get_refr_timer(display.raw()));
  run(app, steps_past_a_slide);
  current = step::one, run(app, steps_past_a_slide);
}

// LVGL keeps the timer of a display's refresh running when its performance monitor is on, and the timer then
// never says that nothing is marked. The wait ends all the same, at the end of a refresh with no change of the
// pages on its way: at rest after one refresh, and past a slide.
void keep_the_refresh_running(lv_event_t* e) {
  lv_timer_resume(lv_display_get_refr_timer(static_cast<lv_display_t*>(lv_event_get_target(e))));
}

void a_refresh_that_never_rests_settles_too(crui::application& app, const crui::display& display, const board_panel& panel) {
  const colors c = the_colors(app, panel);
  [[maybe_unused]] const auto* keeps = lv_display_add_event_cb(display.raw(), &keep_the_refresh_running, LV_EVENT_REFR_START, nullptr);
  lv_obj_invalidate(lv_display_get_screen_active(display.raw()));  // one refresh, and the timer runs from then on
  run(app, steps_past_a_refresh);
  looks at_rest;
  check(crui::spawn(a_wait_looks(display, panel, at_rest)));
  check(!at_rest.done);  // the timer runs: only the end of a refresh says that the display has settled
  run(app, steps_past_a_refresh);
  check(at_rest.done && at_rest.came_to_rest && at_rest.settled == c.one);
  looks in_a_slide;
  current = step::two;
  check(crui::spawn(a_wait_looks(display, panel, in_a_slide)));
  run(app, steps_into_a_slide);
  check(!in_a_slide.done);
  run(app, steps_past_a_slide);
  check(in_a_slide.done && in_a_slide.came_to_rest && in_a_slide.settled == c.two);
  lv_display_remove_event_cb_with_user_data(display.raw(), &keep_the_refresh_running, nullptr);
  current = step::one, run(app, steps_past_a_slide);
}

// A display that is not visible draws nothing, so no refresh ends once its pages stand: the wait asks the display
// itself at each step, and ends when they stand.
void a_display_that_draws_nothing_settles_too(crui::application& app, crui::display& display) {
  run(app, steps_past_a_slide);
  display.set_visible(false);
  run(app, steps_past_a_refresh);
  std::optional<bool> answer;
  current = step::two;
  check(crui::spawn([](const crui::display& on, std::optional<bool>& said) -> crui::task<> { said = co_await crui::settled(on); }(display, answer)));
  run(app, steps_into_a_slide);
  check(!answer && crui::detail::pages_moving() > 0);
  run(app, steps_past_a_slide);
  check(answer && *answer && crui::detail::pages_moving() == 0);
  display.set_visible(true);
  current = step::one, run(app, steps_past_a_slide);
}

// A tree that ends while its pages slide: LVGL deletes the animations with the widgets, and no page moves.
void a_tree_that_ends_in_a_slide_moves_no_page(crui::application& app, crui::view<"obj"> parent) {
  auto tree = crui::mount<pages>(parent);
  if (!tree) return check(false);
  run(app, steps_past_a_slide);
  current = step::two;
  run(app, steps_into_a_slide);
  check(crui::detail::pages_moving() > 0);
  tree->unmount();
  check(crui::detail::pages_moving() == 0);
  current = step::one;
}

// On a display that draws its pages itself, with no pictures and no whole frames, the wait ends when the page
// that came stands in its place.
void the_wait_ends_past_a_slide_that_lvgl_draws(crui::application& app) {
  static crui::frame<width, height> plain;
  crui::display display{app, plain};
  auto tree = crui::mount<pages>(display.screen());
  if (!tree) return check(false);
  run(app, steps_past_a_slide);
  bool answered = false;
  int moving_then = -1;
  current = step::two;
  check(crui::spawn([](const crui::display& on, bool& said, int& moving) -> crui::task<> {
    said = co_await crui::settled(on);
    moving = crui::detail::pages_moving();
  }(display, answered, moving_then)));
  run(app, steps_into_a_slide);
  check(!answered && crui::detail::pages_moving() > 0);
  run(app, steps_past_a_slide);
  check(answered && moving_then == 0);
  current = step::one, run(app, steps_past_a_slide);
}

// The pages that move are counted for the whole program. A second display with nothing to draw ends no refresh
// while they move on the first, so the wait for it asks at each step, and ends when the pages stand.
void the_wait_for_a_display_beside_ends_with_the_pages(crui::application& app) {
  static crui::frame<width, height> plain;
  static crui::frame<width, height> beside;
  crui::display display{app, plain};
  crui::display other{app, beside};
  auto tree = crui::mount<pages>(display.screen());
  if (!tree) return check(false);
  run(app, steps_past_a_slide);
  std::optional<bool> answer;
  current = step::two;
  check(crui::spawn([](const crui::display& on, std::optional<bool>& said) -> crui::task<> { said = co_await crui::settled(on); }(other, answer)));
  run(app, steps_into_a_slide);
  check(!answer);
  run(app, steps_past_a_slide);
  check(answer && *answer);
  current = step::one, run(app, steps_past_a_slide);
}

}  // namespace

// The same pages with no transition: a switch can be run by hand, from start to end, between two looks of a wait.
constexpr auto cut_pages = crui::group(
    {.size = {width * px, height * px}},
    crui::shown(current, crui::is<step::one>(page_one), crui::is<step::two>(page_two), crui::is<step::three>(page_three)));

void bring_page_two_by_hand_and_paint_it(lv_event_t* e) {
  auto& painted = *static_cast<page_painted_at_its_first_refresh*>(lv_event_get_user_data(e));
  if (painted.stage == 0) {
    current = step::two, crui::settle(), ++painted.stage;
  } else if (painted.stage == 1) {
    auto label = crui::widget_with_text(painted.on, "two");
    check(static_cast<bool>(label));
    if (label) paint_the_page(lv_obj_get_parent(label.raw()));
    ++painted.stage;
  }
}

void a_page_switched_by_hand_between_two_looks_is_waited_for(crui::application& app, const crui::display& display,
                                                             const board_panel& panel) {
  const auto draw_the_screen = [&] {
    lv_obj_invalidate(lv_display_get_screen_active(display.raw()));
    run(app, steps_past_a_refresh);
    return panel.middle();
  };
  current = step::two, crui::settle();
  const unsigned two = draw_the_screen();
  current = step::one, crui::settle();
  const unsigned one = draw_the_screen();
  page_painted_at_its_first_refresh painted{display};
  lv_obj_invalidate(lv_display_get_screen_active(display.raw()));
  looks seen;
  check(crui::spawn(a_wait_looks(display, panel, seen)));
  lv_display_add_event_cb(display.raw(), &bring_page_two_by_hand_and_paint_it, LV_EVENT_REFR_READY, &painted);
  run(app, steps_past_a_slide);
  check(painted.stage == 2 && seen.done && seen.came_to_rest && seen.settled != one && seen.settled != two);
  lv_display_remove_event_cb_with_user_data(display.raw(), &bring_page_two_by_hand_and_paint_it, &painted);
  current = step::one, run(app, steps_past_a_slide);
}

// A switch run by hand by a handler of the second frame, which is the frame the wait would have ended with.
void paint_page_one_and_then_bring_page_two_by_hand(lv_event_t* e) {
  auto& painted = *static_cast<page_painted_at_its_first_refresh*>(lv_event_get_user_data(e));
  if (painted.stage == 0) {
    auto label = crui::widget_with_text(painted.on, "one");
    check(static_cast<bool>(label));
    if (label) paint_the_page(lv_obj_get_parent(label.raw()));
    ++painted.stage;
  } else if (painted.stage == 1) {
    current = step::two, crui::settle(), ++painted.stage;
  }
}

void a_page_switched_by_hand_at_the_frame_that_would_count_is_waited_for(crui::application& app, const crui::display& display,
                                                                        const board_panel& panel) {
  current = step::two, crui::settle();
  lv_obj_invalidate(lv_display_get_screen_active(display.raw()));
  run(app, steps_past_a_refresh);
  const unsigned two = panel.middle();
  current = step::one, crui::settle();
  run(app, steps_past_a_refresh);
  page_painted_at_its_first_refresh painted{display};
  lv_obj_invalidate(lv_display_get_screen_active(display.raw()));
  looks seen;
  check(crui::spawn(a_wait_looks(display, panel, seen)));
  lv_display_add_event_cb(display.raw(), &paint_page_one_and_then_bring_page_two_by_hand, LV_EVENT_REFR_READY, &painted);
  run(app, steps_past_a_slide);
  check(painted.stage == 2 && seen.done && seen.came_to_rest && seen.settled == two);
  lv_display_remove_event_cb_with_user_data(display.raw(), &paint_page_one_and_then_bring_page_two_by_hand, &painted);
  current = step::one, run(app, steps_past_a_slide);
}

// A slide can end between a frame drawn on its way and the wait's next step: such a frame is not heard at all.
void a_frame_drawn_while_the_pages_move_is_not_heard(crui::application& app, const crui::display& display) {
  run(app, steps_past_a_slide);
  crui::detail::settled_refresh heard{display.raw()};
  ++crui::detail::pages_moving();
  lv_obj_invalidate(lv_display_get_screen_active(display.raw()));
  run(app, steps_past_a_refresh);
  --crui::detail::pages_moving();
  check(!heard.at && heard.ended == 0);
  lv_obj_invalidate(lv_display_get_screen_active(display.raw()));
  run(app, steps_past_a_refresh);
  check(heard.at && heard.ended == 1);
}

// The frame that brings a switched page is kept, and counts by the time it ended.
void the_frame_of_a_switch_counts_by_the_time_it_ended(crui::application& app, const crui::display& display) {
  [[maybe_unused]] const auto* slow = lv_display_add_event_cb(display.raw(), &take_long_over_a_frame, LV_EVENT_REFR_START, nullptr);
  for (const std::uint32_t late_by : {0U, 1U}) {
    current = step::one, run(app, steps_past_a_slide);
    a_frame_ends_at = lv_tick_get() + slide_ms + late_by;
    current = step::two;
    std::optional<bool> answer;
    check(crui::spawn(a_wait_answers(display, answer, slide_ms * ms)));
    run(app, steps_past_a_refresh);
    check(answer && *answer == (late_by == 0));
  }
  lv_display_remove_event_cb_with_user_data(display.raw(), &take_long_over_a_frame, nullptr);
  current = step::one, run(app, steps_past_a_slide);
}

// A handler of the display that is waited for brings a page on a display beside it, and that takes longer than the
// wait is given. The wait's own display draws nothing for it, so only a look can tell that the frame it heard is old.
void take_long_over_a_page_beside(lv_event_t* e) {
  if (std::exchange(*static_cast<bool*>(lv_event_get_user_data(e)), true)) return;
  current = step::two, crui::settle();
  lv_tick_inc(slide_ms + 1);
}

void a_page_switched_by_hand_on_a_display_beside_is_seen(crui::application& app) {
  static crui::frame<width, height> plain;
  static crui::frame<width, height> beside;
  crui::display display{app, plain};
  crui::display other{app, beside};
  current = step::one;
  auto tree = crui::mount<cut_pages>(other.screen());
  if (!tree) return check(false);
  run(app, steps_past_a_slide);
  lv_obj_invalidate(lv_display_get_screen_active(display.raw()));  // something to draw, so a refresh ends
  std::optional<bool> answer;
  check(crui::spawn(a_wait_answers(display, answer, slide_ms * ms)));
  bool brought = false;
  lv_display_add_event_cb(display.raw(), &take_long_over_a_page_beside, LV_EVENT_REFR_READY, &brought);
  run(app, steps_past_a_slide);
  check(brought && answer && !*answer);
  lv_display_remove_event_cb_with_user_data(display.raw(), &take_long_over_a_page_beside, &brought);
  current = step::one, crui::settle();
}

// A random walk over the moments of a change. A wait is to answer true only when the panel holds what the program
// asked for before the wait, right after it, between its looks, and at the end of the first frame after the
// changes. (What a handler of a later frame asks for is another change, and is not waited for.)
enum class change { none, queued_switch, switch_by_hand, paint, cover };
constexpr int changes = 5;
constexpr int rounds_of_the_walk = 300;
constexpr int most_looks_before_a_change = 4;

class dice {
  std::uint32_t seed_ = 20270102;

 public:
  int below(int sides) {
    seed_ = seed_ * 1103515245U + 12345U;
    return static_cast<int>((seed_ >> 16U) % static_cast<std::uint32_t>(sides));
  }
};

// Every widget of the screen, so that the page that is shown is painted whichever it is.
void paint_everything(lv_obj_t* widget) {
  paint_the_page(widget);
  for (std::uint32_t i = 0; i < lv_obj_get_child_count(widget); ++i) paint_everything(lv_obj_get_child(widget, static_cast<std::int32_t>(i)));
}

struct walked {
  const crui::display& on;
  const looks& seen;  // what is asked for after the answer is not the wait's
  lv_obj_t* cover = nullptr;  // on the top layer, over the middle of the screen
  change at_the_frame = change::none;
  bool framed = false;

  void make(change what) {
    const step next = static_cast<step>((static_cast<int>(current.get()) + 1) % 3);
    switch (what) {
      case change::none: return;
      case change::queued_switch: current = next; return;
      case change::switch_by_hand: current = next, crui::settle(); return;
      case change::paint: paint_everything(lv_display_get_screen_active(on.raw())); return;
      case change::cover:
        if (cover == nullptr) {
          cover = lv_obj_create(lv_display_get_layer_top(on.raw()));
          lv_obj_set_size(cover, width, height);
          lv_obj_set_style_bg_color(cover, blue, LV_PART_MAIN);
        }
        return;
    }
  }
};

void change_at_the_first_frame(lv_event_t* e) {
  auto& walk = *static_cast<walked*>(lv_event_get_user_data(e));
  if (walk.framed || walk.seen.done || crui::detail::pages_moving() != 0 || !crui::detail::deferred().empty()) return;
  walk.framed = true;
  walk.make(walk.at_the_frame);
}

// Page one, built anew: a page that an earlier round painted is not kept.
void start_a_round(crui::application& app) {
  current = step::two, run(app, steps_past_a_slide);
  current = step::one, run(app, steps_past_a_slide);
}

// A walk of changes that show nothing would pass whatever the wait does.
void every_change_of_the_walk_shows(crui::application& app, const crui::display& display, const board_panel& panel) {
  for (const change what : {change::queued_switch, change::switch_by_hand, change::paint, change::cover}) {
    start_a_round(app);
    const unsigned before = panel.middle();
    const looks seen;
    walked walk{display, seen};
    walk.make(what);
    run(app, steps_past_a_slide);
    check(panel.middle() != before);
    if (walk.cover != nullptr) lv_obj_delete(walk.cover);
  }
}

void the_wait_ends_with_what_was_asked_for(crui::application& app, const crui::display& display, const board_panel& panel) {
  every_change_of_the_walk_shows(app, display, panel);
  dice roll;
  for (int round = 0; round < rounds_of_the_walk; ++round) {
    start_a_round(app);
    looks seen;
    walked walk{display, seen};
    const auto random_change = [&] { return static_cast<change>(roll.below(changes)); };
    walk.make(random_change());
    walk.at_the_frame = random_change();
    const bool hears_first = roll.below(2) == 0;
    if (hears_first) lv_display_add_event_cb(display.raw(), &change_at_the_first_frame, LV_EVENT_REFR_READY, &walk);
    check(crui::spawn(a_wait_looks(display, panel, seen)));
    if (!hears_first) lv_display_add_event_cb(display.raw(), &change_at_the_first_frame, LV_EVENT_REFR_READY, &walk);
    walk.make(random_change());
    run(app, roll.below(most_looks_before_a_change));
    const change between = random_change();
    if (!walk.framed && !seen.done) walk.make(between);  // not after the frame, nor after the answer
    run(app, 2 * steps_past_a_slide);
    const unsigned settled = seen.settled;
    lv_obj_invalidate(lv_display_get_screen_active(display.raw()));
    run(app, steps_past_a_refresh);
    const bool held = seen.done && seen.came_to_rest && settled == panel.middle();
    if (!held) std::fprintf(stderr, "round %d: done=%d rest=%d settled=%x last=%x\n", round, seen.done, seen.came_to_rest, settled, panel.middle());
    check(held);
    lv_display_remove_event_cb_with_user_data(display.raw(), &change_at_the_first_frame, &walk);
    if (walk.cover != nullptr) lv_obj_delete(walk.cover);
    if (!held) break;
  }
  current = step::one, run(app, steps_past_a_slide);
}

int main() {
  crui::application app;
  {
    static board_panel panel;
    crui::display display{app, band, panel};
    display.keep_frames(frames);
    display.slide_with(room);
    crui::pointer finger{display};
    {
      auto tree = crui::mount<pages>(display.screen());
      if (!tree) return 1;
      a_display_at_rest_is_settled_at_the_next_step(app, display, panel);
      a_scenario_waits_for_the_page_a_tap_brings(app, display, finger, panel);
      the_wait_ends_with_the_frame_of_the_new_page(app, display, panel);
      a_wait_gives_up_after_its_time(app, display);
      a_wait_that_ends_with_its_owner_leaves_nothing(app, display);
      pages_that_turn_round_are_counted_off(app, display);
      work_that_waits_is_not_settled(app, display, panel);
      a_refresh_that_never_rests_settles_too(app, display, panel);
      a_display_that_draws_nothing_settles_too(app, display);
      a_wait_asked_in_a_refresh_ends_with_its_frame(app, display, panel);
      a_change_after_the_heard_refresh_is_waited_for(app, display, panel);
      a_change_drawn_after_the_heard_refresh_is_waited_for(app, display, panel);
      an_animation_that_never_ends_lets_the_wait_end(app, display);
      a_change_after_the_first_refresh_of_a_new_page_is_waited_for(app, display, panel);
      a_display_at_rest_seen_too_late_has_not_settled(app, display);
      a_wait_that_cannot_hear_its_display_gives_up(app, display);
      a_frame_counts_when_it_ends_within_the_time(app, display);
      a_wait_with_no_memory_for_its_next_step_gives_up(app, display);
      the_wait_ends_with_what_was_asked_for(app, display, panel);  // pages that slide
      a_frame_drawn_while_the_pages_move_is_not_heard(app, display);
    }
    a_tree_that_ends_in_a_slide_moves_no_page(app, display.screen());
    {
      current = step::one;
      auto tree = crui::mount<cut_pages>(display.screen());
      if (!tree) return 1;
      a_page_switched_by_hand_between_two_looks_is_waited_for(app, display, panel);
      a_page_switched_by_hand_at_the_frame_that_would_count_is_waited_for(app, display, panel);
      the_frame_of_a_switch_counts_by_the_time_it_ended(app, display);
      the_wait_ends_with_what_was_asked_for(app, display, panel);  // pages that cut
    }
  }
  the_wait_ends_past_a_slide_that_lvgl_draws(app);
  the_wait_for_a_display_beside_ends_with_the_pages(app);
  a_page_switched_by_hand_on_a_display_beside_is_seen(app);
  return failures == 0 ? 0 : 1;
}
