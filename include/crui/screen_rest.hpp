#pragma once

// A screen that rests while nobody looks at it, and comes back when somebody does: it dims, then goes out.
//
//   constinit crui::screen_rest rest{{.off_after = 10 * crui::sec}};
//   ...
//   rest.start(display);                          // once, after the display is made
//
//   rest.set_attention(crui::attention::away);    // the platform says what its sensor sees
//   shine(rest.level().get());                    // and shows the level: lit, dim or off
//
// The platform says whether the screen is looked at, and why not. It decides nothing: the times and the setting
// are here, on the application's clock, so a test steps through them.
//
//   attention::looked_at   somebody looks. What holds until the platform says something else
//   attention::away        turned away, or nobody is near: the screen dims at once
//   attention::still       nothing says that somebody looks: the screen dims once nothing was touched for
//                          `.still_for`. A device with no sensor says this once, at its start
//
// The level
//
//   - level() is a crui::state: a crui::computed makes the light of the panel from it and from what the user set,
//     so the user's own setting is never written over.
//   - While the screen is off its display is not visible (crui::display::visible): nothing is drawn, and what
//     follows the display pauses. The panel itself is not asked to hide, since a window that hides gets no input.
//     When the screen comes back it is drawn whole; until then a panel may show the frame it last had.
//
// What brings the light back
//
//   - The platform says that the screen is looked at.
//   - An input of a crui::pointer, a crui::touch or a crui::encoder of the display. On a screen that is dim or off the
//     press only wakes it: no widget hears of the press, nor of its moves and its release. So does a turn, until
//     the knob has stood still for a moment. The light then stays for `.lit_for` after the last input
//     (`.still_for` on a device that lies still), and while a finger is down.
//   - wake(), for something that happened, and wake(time) for as long as that needs to be read.
//
// What keeps it
//
//   - `.lit_while = torch_on`: the screen is lit while that crui::state<bool> is true.
//   - const auto lit = rest.hold();   // lit as long as `lit` lives: the rest of a scope, or of a task,
//                                     // and so of the widget that crui::spawn(task, owner) gave the task
//
// Whether it rests at all is `.when`: a crui::rest_when, or a crui::state of one that the user sets.
//
// A tool that drives a device on a desk says what the platform would: rest.pretend(crui::attention::looked_at) keeps
// the screen lit whatever the sensor sees, and rest.pretend(crui::attention::away) lets it dim. stop_pretending()
// goes back to the platform's word. Nothing of it is a setting.
//
// The object allocates one timer and one event of LVGL in start(). It ends with its display, and may then be started
// on another one. Like all of LVGL, use it from the UI thread only.

#include <crui/detail/input_guard.hpp>
#include <crui/detail/missing.hpp>
#include <crui/detail/watch.hpp>
#include <crui/display.hpp>
#include <crui/state.hpp>
#include <crui/units.hpp>

#include <lvgl/lvgl.h>

#include <cstdint>
#include <optional>
#include <utility>

namespace crui::detail {
// This header is read: see crui/detail/missing.hpp.
template <>
inline constexpr bool included<"crui/screen_rest.hpp"> = true;
}  // namespace crui::detail

namespace crui {

// What a platform says of the screen. A screen that is turned away and lies still is `away`.
enum class attention { looked_at, away, still };

// What the screen shows now.
enum class screen_light { lit, dim, off };

// When a screen rests. The numbers are what a crui::keeper stores.
enum class rest_when { never = 0, away = 1, away_or_still = 2 };

namespace detail {

// When to rest: a value, or a state that says it.
struct rest_setting {
  rest_when fixed = rest_when::away_or_still;
  const state<rest_when>* followed = nullptr;

  constexpr rest_setting(rest_when value) : fixed(value) {}
  constexpr rest_setting(const state<rest_when>& value) : followed(&value) {}
  rest_setting(const state<rest_when>&&) = delete("the screen follows the state: give it one that lives as long");

  rest_when now() const { return followed != nullptr ? followed->get() : fixed; }
};

// A state that keeps the screen lit while it is true, or none.
struct lit_switch {
  const state<bool>* followed = nullptr;

  constexpr lit_switch() = default;
  constexpr lit_switch(const state<bool>& on) : followed(&on) {}
  lit_switch(const state<bool>&&) = delete("the screen follows the state: give it one that lives as long");

  bool on() const { return followed != nullptr && followed->get(); }
};

// How long a knob stands still before the turn that woke the screen is over: the steps of one movement of the hand
// come closer together than this.
inline constexpr duration turn_is_over{300};

}  // namespace detail

struct rest_options {
  detail::rest_setting when = rest_when::away_or_still;
  detail::lit_switch lit_while{};
  duration lit_for{10'000};    // after an input or a wake(), while the screen is turned away
  duration still_for{60'000};  // after the device came to lie still, and after the last input on it
  duration off_after{10'000};  // how long the screen is dim before it goes off
  bool goes_off = true;        // false: the screen stays dim
};

namespace detail {

class rest_engine;

}  // namespace detail

// Keeps the screen lit while it lives: const auto lit = rest.hold(); The crui::screen_rest must live longer.
class [[nodiscard]] screen_hold {
  detail::rest_engine* rest_;

 public:
  explicit screen_hold(detail::rest_engine& rest);
  screen_hold(screen_hold&& other) noexcept : rest_(std::exchange(other.rest_, nullptr)) {}
  screen_hold(const screen_hold&) = delete;
  screen_hold& operator=(const screen_hold&) = delete;
  screen_hold& operator=(screen_hold&&) = delete;
  ~screen_hold();
};

namespace detail {

// The one reason to rest is what the platform says, seen through the setting (`wants_rest`). Reasons to stay lit are
// counted (`kept_lit`). While the first holds and none of the others does, the timer runs from one level to the next;
// in every other case the screen is lit and the timer stands.
class rest_engine : input_guard {
  struct follower : watch_node {
    rest_engine* owner = nullptr;
  };

  rest_options how_;
  display* screen_ = nullptr;  // null before start() and after the display has ended
  lv_timer_t* timer_ = nullptr;
  std::uint32_t promised_at_ = 0;  // the light was promised then, for `promised_`: it holds also after what
  duration promised_{};            // keeps the screen lit meanwhile has gone

  attention told_ = attention::looked_at;
  std::optional<attention> pretended_{};
  bool wanted_rest_ = false;
  int holds_ = 0;
  int presses_ = 0;           // the devices that are pressed now
  bool waking_turn_ = false;  // the steps that come now belong to the turn that woke the screen
  std::uint32_t turned_at_ = 0;

  screen_light now_ = screen_light::lit;
  state<screen_light> level_{screen_light::lit};
  follower setting_{};
  follower lit_while_{};

  friend class crui::screen_hold;

 public:
  constexpr explicit rest_engine(rest_options how) : how_(how) {}
  rest_engine(const rest_engine&) = delete;
  rest_engine& operator=(const rest_engine&) = delete;
  ~rest_engine() {
    if (screen_ == nullptr) return;
    lv_display_remove_event_cb_with_user_data(screen_->raw(), &display_ends, this);
    display_access::set_guard(*screen_, nullptr);
    display_access::put_out(*screen_, false);
    end();
  }

  // From now on the screen of `on` rests. A display rests by one crui::screen_rest.
  void start(display& on)
    pre(!started())
    pre(display_access::guard(on) == nullptr)
  {
    timer_ = lv_timer_create(&time_is_up, 0, this);
    contract_assert(timer_ != nullptr);  // LVGL's heap is too small for a timer
    lv_timer_pause(timer_);
    [[maybe_unused]] const auto* ends = lv_display_add_event_cb(on.raw(), &display_ends, LV_EVENT_DELETE, this);
    contract_assert(ends != nullptr);  // LVGL's heap is too small for an event
    screen_ = &on;
    press_began = &a_press_began;
    press_ended = &a_press_ended;
    turned = &a_turn;
    display_access::set_guard(on, this);
    follow(how_.when.followed, setting_, &setting_changed);
    follow(how_.lit_while.followed, lit_while_, &lit_while_changed);
    presses_ = 0;
    waking_turn_ = false;
    promised_ = {};
    wanted_rest_ = wants_rest();
    light(patience());
  }

  bool started() const noexcept { return screen_ != nullptr; }

  // What the screen shows, for whatever makes the light of the panel. Only the crui::screen_rest sets it.
  constexpr const state<screen_light>& level() const noexcept { return level_; }

  // What the platform says of the screen, whenever that changes.
  void set_attention(attention now) {
    const attention before = seen();
    told_ = now;
    look_again(before);
  }

  // Something happened that is worth a look: lit as after an input, or for at least `time`.
  void wake() { light(patience()); }
  void wake(duration time)
    pre(time.ms > 0)
  {
    light(time);
  }

  // Lit while the result lives.
  screen_hold hold() { return screen_hold{*this}; }

  // For a tool: what the platform says does not count until stop_pretending().
  void pretend(attention now) {
    const attention before = seen();
    pretended_ = now;
    look_again(before);
  }
  void stop_pretending() {
    const attention before = seen();
    pretended_.reset();
    look_again(before);
  }

 private:
  attention seen() const { return pretended_.value_or(told_); }

  bool wants_rest() const {
    switch (how_.when.now()) {
      case rest_when::never:
        return false;
      case rest_when::away:
        return seen() == attention::away;
      case rest_when::away_or_still:
        return seen() != attention::looked_at;
    }
    return false;
  }

  bool kept_lit() const { return holds_ > 0 || presses_ > 0 || how_.lit_while.on() || !wants_rest(); }

  // How long the light stays when nothing more happens.
  duration patience() const { return seen() == attention::still ? how_.still_for : how_.lit_for; }

  // What the platform says, or what the tool does in its place, may be another word than before. A screen that is
  // turned away dims at once, also one that was lit for a while.
  void look_again(attention before) {
    if (!started() || seen() == before) return;
    judge();
    if (seen() != attention::away || !wanted_rest_) return;
    promised_ = {};
    if (now_ == screen_light::lit && !kept_lit()) step_down();
  }

  // The reason to rest may have come or gone. A screen that had one keeps the level it has.
  void judge() {
    const bool before = std::exchange(wanted_rest_, wants_rest());
    if (!before || !wanted_rest_) light(patience());
  }

  // The screen is lit, for at least `time`; a longer promise made before holds.
  void light(duration time) {
    if (!started()) return;
    if (left_of_the_promise().ms < time.ms) {
      promised_ = time;
      promised_at_ = lv_tick_get();
    }
    if (kept_lit()) lv_timer_pause(timer_);
    else wait(left_of_the_promise());
    show(screen_light::lit);
  }

  void step_down() {
    lv_timer_pause(timer_);
    const bool dims = now_ == screen_light::lit && (how_.off_after.ms > 0 || !how_.goes_off);
    if (dims && how_.goes_off) wait(how_.off_after);
    show(dims ? screen_light::dim : screen_light::off);
  }

  // The level is told last: whoever follows it may wake the screen again, and that word is then the newest.
  void show(screen_light level) {
    now_ = level;
    display_access::put_out(*screen_, now_ == screen_light::off);
    level_ = now_;
  }

  void wait(duration time) {
    lv_timer_set_period(timer_, time.ms);
    lv_timer_reset(timer_);
    lv_timer_resume(timer_);
  }
  duration left_of_the_promise() const {
    const std::uint32_t gone = lv_tick_elaps(promised_at_);
    return {gone < promised_.ms ? promised_.ms - gone : 0};
  }
  static void time_is_up(lv_timer_t* t) { static_cast<rest_engine*>(lv_timer_get_user_data(t))->step_down(); }

  // ---- inputs ----

  static rest_engine& of(input_guard& g) { return static_cast<rest_engine&>(g); }

  static bool a_press_began(input_guard& g) {
    rest_engine& self = of(g);
    const bool rested = self.now_ != screen_light::lit;
    ++self.presses_;
    self.waking_turn_ = false;
    self.light(self.patience());
    return rested;
  }
  // A press that began before start() is not counted.
  static void a_press_ended(input_guard& g) {
    rest_engine& self = of(g);
    if (self.presses_ > 0) --self.presses_;
    self.light(self.patience());
  }
  static bool a_turn(input_guard& g) {
    rest_engine& self = of(g);
    const bool goes_on = self.waking_turn_ && lv_tick_elaps(self.turned_at_) < turn_is_over.ms;
    self.waking_turn_ = goes_on || self.now_ != screen_light::lit;
    self.turned_at_ = lv_tick_get();
    self.light(self.patience());
    return self.waking_turn_;
  }

  // ---- what is followed ----

  template <class T>
  void follow(const state<T>* source, follower& node, void (*changed)(watch_node&)) {
    if (source == nullptr) return;
    node.owner = this;
    node.changed = changed;
    graph_access::watchers(*source).append(node);
  }
  static void setting_changed(watch_node& n) { static_cast<follower&>(n).owner->judge(); }
  static void lit_while_changed(watch_node& n) {
    rest_engine& self = *static_cast<follower&>(n).owner;
    self.light(self.patience());
  }

  // ---- the end ----

  // The display is deleted, and its guard with it.
  static void display_ends(lv_event_t* e) { static_cast<rest_engine*>(lv_event_get_user_data(e))->end(); }
  void end() {
    watch_list::remove(setting_);
    watch_list::remove(lit_while_);
    lv_timer_delete(timer_);
    timer_ = nullptr;
    screen_ = nullptr;
  }
};

}  // namespace detail

inline screen_hold::screen_hold(detail::rest_engine& rest) : rest_(&rest) {
  ++rest.holds_;
  rest.light(rest.patience());
}

inline screen_hold::~screen_hold() {
  if (rest_ == nullptr) return;
  --rest_->holds_;
  rest_->light(rest_->patience());
}

// A screen that rests: see the top of this file. It is a template only so that a program that lacks this header is
// told which one it needs.
template <class O>
  requires detail::included<"crui/screen_rest.hpp">
class screen_rest<O> : public detail::rest_engine {
 public:
  constexpr screen_rest() : detail::rest_engine(rest_options{}) {}
  constexpr explicit screen_rest(rest_options how) : detail::rest_engine(how) {}
};

screen_rest() -> screen_rest<>;
explicit screen_rest(rest_options) -> screen_rest<>;

}  // namespace crui
