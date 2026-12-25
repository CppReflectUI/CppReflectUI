// crui::screen_rest: a screen that dims and goes off while nobody looks at it, and what brings it back. The clock is
// moved by hand. The last test takes random steps at every moment of the timers and compares the screen with a second,
// simpler statement of the rules.
#include <crui/crui.hpp>
#include <crui/encoder.hpp>
#include <crui/pointer.hpp>
#include <crui/screen_rest.hpp>
#include <crui/touch.hpp>

#include "check.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <optional>
#include <random>
#include <span>
#include <type_traits>
#include <utility>

namespace {

using namespace crui::units;
using crui::attention;
using crui::rest_when;
using crui::screen_light;

constexpr int width = 100, height = 60;
constexpr crui::duration tick = 10 * ms;
constexpr crui::duration lit_for = 1000 * ms;
constexpr crui::duration still_for = 3000 * ms;
constexpr crui::duration off_after = 500 * ms;
constexpr crui::rest_options short_times{.lit_for = lit_for, .still_for = still_for, .off_after = off_after};

static_assert(!std::is_copy_constructible_v<crui::screen_hold> && !std::is_copy_constructible_v<crui::screen_rest<>>);
// The numbers that a crui::keeper has stored must not change.
static_assert(std::to_underlying(rest_when::never) == 0 && std::to_underlying(rest_when::away) == 1 &&
              std::to_underlying(rest_when::away_or_still) == 2);

int clicks = 0, presses = 0, swipes = 0, steps_taken = 0;
constexpr auto ui = crui::group(
    {.size = {width * px, height * px}, .on_turned = [](crui::counter steps) { steps_taken += steps.value; }},
    crui::button({.id = "go",
                  .gesture_bubble = false,
                  .size = {width * px, height * px},
                  .on_clicked = [] { ++clicks; },
                  .on_gesture = [] { ++swipes; },
                  .on_pressed = [] { ++presses; }}));

constexpr crui::point middle{width / 2, height / 2};

// How much of the screen was drawn.
int drawn = 0;
void count_drawn(crui::area) { ++drawn; }

constinit crui::frame<width, height> frame;

// A program with one screen, whose time is moved by hand.
struct program {
  crui::application app{};
  crui::display display{app, frame, &count_drawn};
  crui::encoder<> knob{display};
  crui::pointer<> finger{display};
  crui::mounted<ui> root{};

  program() { check(root.mount(display.screen()).has_value()); pass(tick); }
  void pass(crui::duration time) {
    for (std::uint32_t gone = 0; gone < time.ms; gone += tick.ms) app.advance(tick), app.step();
  }
  void tap() {
    finger.press(middle);
    pass(50 * ms);
    finger.release();
    pass(50 * ms);
  }
};

void forget() { clicks = presses = swipes = steps_taken = 0; }

bool shows(const crui::screen_rest<>& rest, screen_light level) { return rest.level().get() == level; }

void turned_away_it_dims_at_once_and_then_goes_off() {
  program p;
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  p.pass(20'000 * ms);
  check(shows(rest, screen_light::lit) && rest.started());  // looked at, as long as no platform says anything
  rest.set_attention(attention::away);
  check(shows(rest, screen_light::dim) && p.display.visible());
  p.pass({off_after.ms - tick.ms});
  check(shows(rest, screen_light::dim));
  p.pass(tick);
  check(shows(rest, screen_light::off) && !p.display.visible());
  p.pass(60'000 * ms);
  check(shows(rest, screen_light::off));

  drawn = 0;
  p.root.get<"go">().set({.x = 5 * px});
  p.pass(100 * ms);
  check(drawn == 0);  // nothing is drawn on a screen that is off
  rest.set_attention(attention::looked_at);
  check(shows(rest, screen_light::lit) && p.display.visible());
  p.pass(100 * ms);
  check(drawn > 0);
  p.pass(20'000 * ms);
  check(shows(rest, screen_light::lit));
}

void still_it_waits_since_the_last_touch() {
  program p;
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  rest.set_attention(attention::still);
  p.pass(2000 * ms);
  check(shows(rest, screen_light::lit));
  p.tap();  // 100 ms, and the finger lifts in their middle
  p.pass({still_for.ms - 100});
  check(shows(rest, screen_light::lit));
  p.pass(100 * ms);
  check(shows(rest, screen_light::dim));
  p.pass(off_after);
  check(shows(rest, screen_light::off));
  // Said again, or turned away as well, it stays as it is; picked up, it is lit.
  rest.set_attention(attention::still);
  rest.set_attention(attention::away);
  rest.set_attention(attention::still);
  check(shows(rest, screen_light::off));
  rest.set_attention(attention::looked_at);
  check(shows(rest, screen_light::lit));
  // Lit and still, it dims at once when it is turned away.
  rest.set_attention(attention::still);
  p.pass(500 * ms);
  rest.set_attention(attention::away);
  check(shows(rest, screen_light::dim));
}

// A touch on a screen that rests, dim or off: no widget hears of it, and the one after it is a touch like any other.
void a_touch_only_wakes_it(crui::duration rested, screen_light before) {
  program p;
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  rest.set_attention(attention::away);
  p.pass(rested);
  check(shows(rest, before));
  forget();
  p.finger.press(middle);
  p.pass(50 * ms);
  check(shows(rest, screen_light::lit) && !lv_obj_has_state(p.root.get<"go">().raw(), LV_STATE_PRESSED));
  for (int x = middle.x; x >= 0; x -= 10) p.finger.move({x, middle.y}), p.pass(40 * ms);
  p.pass(5000 * ms);
  check(shows(rest, screen_light::lit));  // a finger that is down keeps it lit
  p.finger.release();
  p.pass(tick);
  check(clicks == 0 && presses == 0 && swipes == 0);
  p.pass({lit_for.ms - 2 * tick.ms});
  check(shows(rest, screen_light::lit));
  p.pass({2 * tick.ms});
  check(shows(rest, screen_light::dim));

  p.tap();
  check(presses == 0 && clicks == 0);
  p.tap();
  check(presses == 1 && clicks == 1 && shows(rest, screen_light::lit));
}

// A press and its release between two reads of LVGL are both kept back, and a press on a lit screen is not.
void a_short_touch_is_taken_whole() {
  program p;
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  rest.set_attention(attention::away);
  forget();
  p.finger.press(middle);
  p.finger.release();
  p.finger.press(middle);
  p.finger.release();
  p.pass(100 * ms);
  check(clicks == 1);  // the first wakes, the second is a tap
}

void two_fingers_wake_it_as_one_does() {
  program p;
  crui::touch panel{p.display};
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  rest.set_attention(attention::away);
  forget();
  panel.press(0, middle);
  p.pass(50 * ms);
  panel.press(1, {10, 10});
  p.pass(50 * ms);
  panel.release(0);
  p.pass(50 * ms);
  check(shows(rest, screen_light::lit) && presses == 0);  // one finger is still down: the same touch
  panel.release(1);
  p.pass(50 * ms);
  check(presses == 0 && clicks == 0);
  panel.press(0, middle);
  p.pass(50 * ms);
  panel.release(0);
  p.pass(50 * ms);
  check(presses == 1 && clicks == 1);
}

crui::pointer_sample asked{};

void a_polled_pointer_wakes_it_too() {
  program p;
  crui::pointer panel{p.display, [] { return asked; }};
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  rest.set_attention(attention::away);
  forget();
  asked = {middle, crui::pressed};
  p.pass(100 * ms);
  asked.state = crui::released;
  p.pass(100 * ms);
  check(shows(rest, screen_light::lit) && presses == 0 && clicks == 0);
  asked.state = crui::pressed;
  p.pass(100 * ms);
  asked.state = crui::released;
  p.pass(100 * ms);
  check(presses == 1 && clicks == 1);
}

void a_turn_wakes_it_and_does_nothing_until_the_knob_has_stood_still() {
  program p;
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  rest.set_attention(attention::away);
  p.pass(off_after);
  forget();
  for (int i = 0; i < 4; ++i) {
    p.knob.turn(crui::counter{1});
    p.pass(200 * ms);
  }
  check(shows(rest, screen_light::lit) && steps_taken == 0);  // one movement of the hand
  p.pass(200 * ms);
  p.knob.turn(crui::counter{2});
  p.pass(tick);
  p.knob.turn(crui::counter{-1});
  p.pass(tick);
  check(steps_taken == 1);
  p.pass(lit_for);
  check(shows(rest, screen_light::dim));  // a second after the last turn
  // A tap ends the turn that woke it, so the next step counts.
  p.knob.turn(crui::counter{1});
  p.pass(tick);
  p.tap();
  p.knob.turn(crui::counter{1});
  p.pass(tick);
  check(steps_taken == 2);
}

int button_events = 0;

void the_button_of_the_knob_only_wakes_it() {
  program p;
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  rest.set_attention(attention::away);
  lv_obj_add_event_cb(p.root.get<"go">().raw(), [](lv_event_t*) { ++button_events; }, LV_EVENT_CLICKED, nullptr);
  forget();
  const auto press = [&p] {
    p.knob.press();
    p.pass(50 * ms);
    p.knob.release();
    p.pass(50 * ms);
  };
  press();
  check(shows(rest, screen_light::lit) && button_events == 0 && clicks == 0);
  press();
  check(button_events == 1 && clicks == 1);
}

void something_that_happened_wakes_it_for_as_long_as_it_needs() {
  program p;
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  rest.set_attention(attention::away);
  p.pass(off_after);
  rest.wake(4000 * ms);
  check(shows(rest, screen_light::lit) && p.display.visible());
  p.pass(1000 * ms);
  p.tap();
  rest.wake();  // a shorter time does not cut the longer one
  p.pass(2800 * ms);
  check(shows(rest, screen_light::lit));
  p.pass(100 * ms);
  check(shows(rest, screen_light::dim));
  rest.wake();
  p.pass({lit_for.ms - tick.ms});
  check(shows(rest, screen_light::lit));
  p.pass(tick);
  check(shows(rest, screen_light::dim));
  // The arm that goes down ends it, and so does nothing while the screen is looked at.
  rest.set_attention(attention::looked_at);
  rest.wake(4000 * ms);
  p.pass(5000 * ms);
  check(shows(rest, screen_light::lit));
  rest.wake(4000 * ms);
  rest.set_attention(attention::away);
  check(shows(rest, screen_light::dim));
}

crui::task<> keep_lit(crui::screen_rest<>& rest) {
  const auto lit = rest.hold();
  co_await crui::sleep(3'600'000 * ms);
}

void a_hold_keeps_it_lit_and_ends_with_its_scope_or_its_widget() {
  program p;
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  rest.set_attention(attention::away);
  p.pass(off_after);
  {
    auto first = rest.hold();
    const auto moved = std::move(first);
    const auto second = rest.hold();
    check(shows(rest, screen_light::lit));
    p.pass(60'000 * ms);
    rest.set_attention(attention::still);
    rest.set_attention(attention::away);
    check(shows(rest, screen_light::lit));
  }
  p.pass({lit_for.ms - tick.ms});
  check(shows(rest, screen_light::lit));
  p.pass(tick);
  check(shows(rest, screen_light::dim));

  crui::obj card{lv_obj_create(p.display.screen().raw())};
  check(crui::spawn(keep_lit(rest), card));
  p.pass(60'000 * ms);
  check(shows(rest, screen_light::lit));
  lv_obj_delete(card.raw());
  p.pass(lit_for);
  check(shows(rest, screen_light::dim));
}

void it_follows_the_setting_and_the_switch() {
  program p;
  crui::state<rest_when> when{rest_when::away};
  crui::state<bool> torch{false};
  crui::screen_rest rest{{.when = when, .lit_while = torch, .lit_for = lit_for, .still_for = still_for, .off_after = off_after}};
  rest.start(p.display);
  rest.set_attention(attention::still);
  p.pass(60'000 * ms);
  check(shows(rest, screen_light::lit));  // it lies still, which this setting takes for looked at
  rest.set_attention(attention::away);
  check(shows(rest, screen_light::dim));
  torch = true;
  p.pass(60'000 * ms);
  check(shows(rest, screen_light::lit));
  torch = false;
  p.pass(lit_for);
  check(shows(rest, screen_light::dim));
  p.pass(off_after);
  when = rest_when::never;
  check(shows(rest, screen_light::lit));
  p.pass(60'000 * ms);
  check(shows(rest, screen_light::lit));
  when = rest_when::away_or_still;
  p.pass(lit_for);
  check(shows(rest, screen_light::dim));  // still turned away
  rest.set_attention(attention::still);
  p.pass(off_after);
  check(shows(rest, screen_light::off));
  when = rest_when::away;
  check(shows(rest, screen_light::lit));  // lying still is no reason any more
}

void a_tool_speaks_for_the_sensor() {
  program p;
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  rest.set_attention(attention::away);
  p.pass(off_after);
  rest.pretend(attention::looked_at);
  check(shows(rest, screen_light::lit));
  rest.set_attention(attention::still);
  rest.set_attention(attention::away);
  p.pass(60'000 * ms);
  check(shows(rest, screen_light::lit));
  rest.stop_pretending();
  check(shows(rest, screen_light::dim));  // the sensor's last word counts again
  rest.set_attention(attention::looked_at);
  rest.pretend(attention::away);
  check(shows(rest, screen_light::dim));
  p.tap();
  check(shows(rest, screen_light::lit));  // the rules are the same
  p.pass(lit_for);
  check(shows(rest, screen_light::dim));
  rest.stop_pretending();
  check(shows(rest, screen_light::lit));
}

void it_may_stay_dim_or_skip_the_dim() {
  program p;
  {
    crui::screen_rest rest{{.off_after = 0 * ms, .goes_off = false}};
    rest.start(p.display);
    rest.set_attention(attention::away);
    p.pass(60'000 * ms);
    check(shows(rest, screen_light::dim) && p.display.visible());
  }
  crui::screen_rest at_once{{.off_after = 0 * ms}};
  at_once.start(p.display);
  at_once.set_attention(attention::away);
  check(shows(at_once, screen_light::off));
}

// The platform hides a window and shows it again while the screen rests: neither undoes the other.
void the_platform_and_the_rest_hide_it_each_for_itself() {
  program p;
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  rest.set_attention(attention::away);
  p.pass(off_after);
  p.display.set_visible(false);
  p.display.set_visible(true);
  check(!p.display.visible());
  p.display.hide();
  rest.set_attention(attention::looked_at);
  check(shows(rest, screen_light::lit) && !p.display.visible());
  p.display.show();
  check(p.display.visible());
}

void it_ends_with_its_display_and_starts_again() {
  static constinit crui::screen_rest rest{short_times};
  rest.set_attention(attention::away);  // before there is a display it is only taken note of
  check(!rest.started() && shows(rest, screen_light::lit));
  rest.wake();
  for (int i = 0; i < 2; ++i) {
    program p;
    rest.start(p.display);
    check(shows(rest, screen_light::lit));
    p.pass(lit_for);
    check(shows(rest, screen_light::dim));
    p.pass(off_after);
    check(!p.display.visible());
  }
  check(!rest.started());
  rest.set_attention(attention::looked_at);
  {
    program p;
    {
      crui::screen_rest shorter{short_times};
      shorter.start(p.display);
      shorter.set_attention(attention::away);
      p.pass(off_after);
      check(!p.display.visible());
    }
    check(p.display.visible());  // the rest ended before its display: the screen is as it was
    p.tap();
    rest.start(p.display);
  }
}

void a_device_that_ends_while_it_is_pressed_holds_nothing() {
  program p;
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  rest.set_attention(attention::away);
  {
    crui::pointer mouse{p.display};
    crui::encoder<> other{p.display};
    crui::touch panel{p.display};
    mouse.press(middle);
    other.press();
    panel.press(0, middle);
    p.pass(3000 * ms);
    check(shows(rest, screen_light::lit));
  }
  p.pass(lit_for);
  check(shows(rest, screen_light::dim));
}

// A press that began before the rest was started ends in it: it was never counted.
void a_press_older_than_the_rest_is_not_counted() {
  program p;
  p.finger.press(middle);
  p.pass(50 * ms);
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  p.finger.release();
  p.pass(50 * ms);
  p.finger.press(middle);
  p.pass(50 * ms);
  rest.set_attention(attention::away);
  p.pass(3000 * ms);
  check(shows(rest, screen_light::lit));
  p.finger.release();
  p.pass(50 * ms);
  p.pass(lit_for);
  check(shows(rest, screen_light::dim));
}

// Whoever follows the level may wake the screen as it goes off: the newest word holds.
void a_follower_may_wake_it_as_it_goes_off() {
  program p;
  static crui::screen_rest<>* resting = nullptr;
  static int woken = 0;
  crui::screen_rest rest{short_times};
  resting = &rest;
  crui::effect wakes{[](screen_light now) {
                       if (now == screen_light::off && woken++ == 0) resting->wake();
                     },
                     rest.level()};
  wakes.start();
  rest.start(p.display);
  rest.set_attention(attention::away);
  p.pass(off_after);
  check(woken == 1 && shows(rest, screen_light::lit) && p.display.visible());
  p.pass(lit_for);
  p.pass(off_after);
  check(woken == 2 && shows(rest, screen_light::off) && !p.display.visible());
  drawn = 0;
  rest.wake();
  p.pass(100 * ms);
  check(drawn > 0);
}

void a_change_allocates_nothing() {
  program p;
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  const auto cycle = [&] {
    rest.set_attention(attention::away);
    p.pass(off_after);
    p.tap();
    const auto lit = rest.hold();
    rest.set_attention(attention::looked_at);
    p.pass(100 * ms);
  };
  cycle();
  const auto before = p.app.heap().used;
  cycle();
  check(p.app.heap().used == before);
}

// The code of docs/screen-rest.md.
namespace page {

//! [policy]
// What the wearer chose, and what must stay lit.
constinit crui::state<crui::rest_when> rests{crui::rest_when::away};
constinit crui::state<bool> torch{false};
constinit crui::state<crui::percent> brightness{80 * pct};

constinit crui::screen_rest rest{{.when = rests, .lit_while = torch}};

// The light of the panel: the wearer's own, less while the screen rests.
constinit crui::computed light{
    [](crui::percent own, crui::screen_light now) {
      if (now == crui::screen_light::off) return 0 * pct;
      return now == crui::screen_light::dim ? 10 * pct : own;
    },
    brightness, rest.level()};
//! [policy]

int panel = 0;  // what the panel was told
void shine(crui::percent now) { panel = now.value; }

//! [hold]
// The screen is lit until the measurement is over, or its page is gone.
crui::task<> measure() {
  const auto lit = rest.hold();
  co_await crui::sleep(30 * crui::sec);
}
//! [hold]

void it_all_works_together() {
  program p;
  crui::display& display = p.display;
  crui::obj page{lv_obj_create(display.screen().raw())};
  //! [start]
  rest.start(display);
  crui::effect shines{&shine, light};
  shines.start();
  //! [start]
  check(panel == 80);
  //! [platform]
  rest.set_attention(crui::attention::away);  // the sensor sees the arm go down
  //! [platform]
  check(panel == 10);
  p.pass(10'000 * ms);
  check(panel == 0 && brightness.get().value == 80);
  //! [wake]
  rest.wake(5 * crui::sec);  // a message arrived: time to read it
  //! [wake]
  check(panel == 80);
  //! [spawn]
  const bool measuring = crui::spawn(measure(), page);
  //! [spawn]
  check(measuring);
  p.pass(29'000 * ms);
  check(panel == 80);
  p.pass(12'000 * ms);
  check(panel == 10);
}

}  // namespace page

// ---- the random walk ------------------------------------------------------------------------

// The rules said once more, with points in time in place of a timer: the screen is lit until `lit_until`, dim until
// `off_after` later, and off from then on, unless something keeps it lit.
struct expected {
  std::uint32_t now = 0;
  attention told = attention::looked_at;
  std::optional<attention> pretended{};
  rest_when when = rest_when::away_or_still;
  bool torch = false, down = false, held = false, wanted = false;
  std::uint32_t lit_until = 0;

  attention seen() const { return pretended.value_or(told); }
  bool wants() const {
    if (when == rest_when::never || seen() == attention::looked_at) return false;
    return when == rest_when::away_or_still || seen() == attention::away;
  }
  bool kept() const { return torch || down || held || !wants(); }
  screen_light level() const {
    if (kept() || now < lit_until) return screen_light::lit;
    return now < lit_until + off_after.ms ? screen_light::dim : screen_light::off;
  }
  std::uint32_t patience() const { return seen() == attention::still ? still_for.ms : lit_for.ms; }
  void light(std::uint32_t time) { lit_until = std::max(lit_until, now + time); }
  void judged(attention before) {
    const bool wanted_before = std::exchange(wanted, wants());
    if (wanted && !wanted_before) light(patience());
    if (seen() == attention::away && before != attention::away && wanted) lit_until = std::min(lit_until, now);
  }
};

struct walk {
  program p{};
  crui::state<rest_when> when{rest_when::away_or_still};
  crui::state<bool> torch{false};
  crui::screen_rest<> rest{
      crui::rest_options{.when = when, .lit_while = torch, .lit_for = lit_for, .still_for = still_for, .off_after = off_after}};
  std::optional<crui::screen_hold> hold{};
  expected want{};
  bool shown = true;
  bool wakes_only = false;  // the press that is down began on a screen that rested
  std::mt19937 dice;

  explicit walk(unsigned seed) : dice(seed) { rest.start(p.display); }

  int roll(int sides) { return std::uniform_int_distribution<int>{0, sides - 1}(dice); }

  void tick_once() {
    p.pass(tick);
    want.now += tick.ms;
  }
  // The level agrees, and the display is visible when both the platform and the rest say so.
  void agree() const {
    check(rest.level().get() == want.level());
    check(p.display.visible() == (shown && want.level() != screen_light::off));
  }

  void say() {
    const attention before = want.seen();
    const auto word = static_cast<attention>(roll(3));
    if (roll(4) != 0) rest.set_attention(word), want.told = word;
    else if (roll(2) == 0) rest.pretend(word), want.pretended = word;
    else rest.stop_pretending(), want.pretended.reset();
    want.judged(before);
  }
  void set() {
    want.when = static_cast<rest_when>(roll(3));
    when = want.when;
    want.judged(want.seen());
  }
  void press() {
    const int presses_before = presses;
    const bool rested = want.level() != screen_light::lit;
    p.finger.press(middle);
    tick_once();
    wakes_only = presses == presses_before;
    // At the very moment of a deadline either order is right: the screen dims and the press wakes it, or it does not.
    const bool on_the_edge = !rested && want.level() != screen_light::lit;
    if (!on_the_edge) check(wakes_only == rested);
    want.down = true;
  }
  void lift() {
    const int clicks_before = clicks;
    p.finger.release();
    tick_once();
    if (wakes_only) check(clicks == clicks_before);
    want.down = false;
    want.light(want.patience());
  }
  void press_or_lift() { want.down ? lift() : press(); }
  void turn() {
    p.knob.turn(crui::counter{1});
    tick_once();
    want.light(want.patience());
  }
  void hold_or_let_go() {
    want.held = !want.held;
    if (want.held) return static_cast<void>(hold.emplace(rest.hold()));
    hold.reset();
    want.light(want.patience());
  }
  void light_the_torch() {
    want.torch = !want.torch;
    torch = want.torch;
    if (!want.torch) want.light(want.patience());
  }
  void wake() {
    const std::uint32_t time = tick.ms * static_cast<std::uint32_t>(1 + roll(300));
    rest.wake({time});
    want.light(time);
  }

  void wake_or_hide() {
    if (roll(2) == 0) return wake();
    shown = !shown;
    p.display.set_visible(shown);
  }

  void step() {
    static constexpr void (walk::*steps[])(){
        &walk::say,  &walk::say,  &walk::set,          &walk::press_or_lift, &walk::press_or_lift,
        &walk::turn, &walk::hold_or_let_go, &walk::light_the_torch, &walk::wake_or_hide};
    (this->*steps[roll(std::size(steps))])();
    agree();
    for (int i = roll(5) == 0 ? roll(400) : roll(6); i > 0; --i) tick_once(), agree();
  }

  // Every reason goes, somebody looks: nothing of the walk is left.
  void settle() {
    if (want.down) press_or_lift();
    if (want.held) hold_or_let_go();
    if (want.torch) light_the_torch();
    p.display.set_visible(shown = true);
    rest.stop_pretending();
    rest.set_attention(attention::looked_at);
    want = {.now = want.now, .when = want.when, .lit_until = want.now};
    tick_once();
    agree();
    p.pass(400 * ms);  // the turn is over
    want.now += 400;
    forget();
    p.tap();
    want.now += 100;
    p.knob.turn(crui::counter{1});
    tick_once();
    check(presses == 1 && clicks == 1 && steps_taken == 1);  // the first input of a lit screen reaches it
    check(lv_display_is_invalidation_enabled(p.display.raw()));
  }
};

void steps_at_any_moment_leave_what_the_rules_say() {
  constexpr int walks = 40, rounds = 5, steps = 60;
  for (unsigned seed = 1; seed <= walks; ++seed) {
    const int before = failures;
    walk w{seed};
    for (int round = 0; round < rounds; ++round) {
      for (int i = 0; i < steps; ++i) w.step();
      w.settle();
    }
    if (failures != before) return static_cast<void>(std::printf("the walk with the seed %u\n", seed));
  }
}

int broken(const char* which) {
  program p;
  crui::screen_rest rest{short_times};
  rest.start(p.display);
  if (std::strcmp(which, "twice") == 0) rest.start(p.display);
  crui::screen_rest other{short_times};
  if (std::strcmp(which, "two") == 0) other.start(p.display);
  if (std::strcmp(which, "no_time") == 0) rest.wake({static_cast<std::uint32_t>(failures)});
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1) return broken(argv[1]);
  turned_away_it_dims_at_once_and_then_goes_off();
  still_it_waits_since_the_last_touch();
  a_touch_only_wakes_it(tick, screen_light::dim);
  a_touch_only_wakes_it(off_after, screen_light::off);
  a_short_touch_is_taken_whole();
  two_fingers_wake_it_as_one_does();
  a_polled_pointer_wakes_it_too();
  a_turn_wakes_it_and_does_nothing_until_the_knob_has_stood_still();
  the_button_of_the_knob_only_wakes_it();
  something_that_happened_wakes_it_for_as_long_as_it_needs();
  a_hold_keeps_it_lit_and_ends_with_its_scope_or_its_widget();
  it_follows_the_setting_and_the_switch();
  a_tool_speaks_for_the_sensor();
  it_may_stay_dim_or_skip_the_dim();
  the_platform_and_the_rest_hide_it_each_for_itself();
  it_ends_with_its_display_and_starts_again();
  a_device_that_ends_while_it_is_pressed_holds_nothing();
  a_press_older_than_the_rest_is_not_counted();
  a_follower_may_wake_it_as_it_goes_off();
  a_change_allocates_nothing();
  page::it_all_works_together();
  steps_at_any_moment_leave_what_the_rules_say();
  return failures == 0 ? 0 : 1;
}
