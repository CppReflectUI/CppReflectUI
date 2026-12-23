#pragma once

// A scenario: a test of a program as its user meets it, written as a task whose steps each carry a
// sentence. The same source runs on a host, where the test moves the clock, and on a device, where
// the clock is real, because a step waits as any task does and the application runs meanwhile.
//
//   crui::task<> the_grid_follows(crui::scenario& s, crui::pointer<>& finger, crui::obj tile) {
//     crui::track<> seen{tile};
//     s.step("Rest a finger on the grid");
//     finger.press(middle);
//     co_await crui::sleep(3000 * crui::ms);
//     s.expect("Nothing moves under a finger that rests", seen.still());
//     s.step("Move it to the left");
//     ...
//     s.expect("The tile went left and never back", seen.moved().x < 0 && seen.one_way());
//     s.done();
//   }
//
// What it says goes to a function of the program, one line at a time: a board prints the line to
// its console, a host to its output. `tools/scenario_report.py` makes a report of the lines.
//
//   SCENARIO <name>
//   STEP <number> <sentence>
//   PASS <sentence>            an expectation that held
//   FAIL <sentence>            one that did not
//   MEASURE <name> <value> <unit>
//   RESULT <name> <passed> passed <failed> failed
//
// A scenario and a track are not copied or moved, and allocate nothing. A track must not outlive
// the display of its widget; it stops when its widget is deleted.

#include "application.hpp"
#include "display.hpp"
#include "units.hpp"
#include "view.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string_view>

namespace crui {

// Takes one line of a scenario's report, without a line break.
using scenario_sink = void (*)(std::string_view line);

// The longest line of a scenario's report, in characters: a longer one is cut.
inline constexpr std::size_t longest_scenario_line = 160;

namespace detail {

// One line of a report, put together from texts and numbers.
class report_line {
  std::array<char, longest_scenario_line> text_{};
  std::size_t size_ = 0;

 public:
  report_line& operator<<(std::string_view part) {
    for (std::size_t i = 0; i < part.size() && size_ < text_.size(); ++i) text_[size_++] = part[i];
    return *this;
  }

  report_line& operator<<(long long number) {
    const auto end = std::to_chars(text_.data() + size_, text_.data() + text_.size(), number);
    if (end.ec == std::errc{}) size_ = static_cast<std::size_t>(end.ptr - text_.data());
    return *this;
  }

  std::string_view text() const { return {text_.data(), size_}; }
};

}  // namespace detail

class scenario {
  std::string_view name_;
  scenario_sink out_ = nullptr;
  int step_ = 0;
  int passed_ = 0;
  int failed_ = 0;
  bool done_ = false;

 public:
  // Says the scenario's name. `name` must outlive the scenario (a literal does); a sentence is read
  // only during the call that takes it.
  scenario(std::string_view name, scenario_sink out)
    pre(out != nullptr)
      : name_(name), out_(out) {
    out_((detail::report_line{} << "SCENARIO " << name_).text());
  }

  scenario(const scenario&) = delete;
  scenario& operator=(const scenario&) = delete;

  // What the user does next, in a sentence.
  void step(std::string_view sentence) {
    out_((detail::report_line{} << "STEP " << ++step_ << " " << sentence).text());
  }

  // What the user must see now, in a sentence. Returns `holds`.
  bool expect(std::string_view sentence, bool holds) {
    ++(holds ? passed_ : failed_);
    out_((detail::report_line{} << (holds ? "PASS " : "FAIL ") << sentence).text());
    return holds;
  }

  // A number for the report, such as a delay or the bytes of a heap.
  void measure(std::string_view name, long long value, std::string_view unit) {
    out_((detail::report_line{} << "MEASURE " << name << " " << value << " " << unit).text());
  }

  // The end of the scenario: says the result.
  void done() {
    done_ = true;
    out_((detail::report_line{} << "RESULT " << name_ << " " << passed_ << " passed " << failed_ << " failed").text());
  }

  bool finished() const { return done_; }
  int passed() const { return passed_; }
  int failed() const { return failed_; }

  // Whether it ended and every expectation held.
  bool succeeded() const { return done_ && failed_ == 0; }
};

// Where a widget stood on the screen at a time, as LVGL's clock had it.
struct sighting {
  duration at;
  area where;
  bool hidden = false;
  friend constexpr bool operator==(const sighting&, const sighting&) = default;
};

namespace detail {

// What a track keeps besides its sightings. No template, so that the handlers are one function each.
struct track_core {
  lv_obj_t* widget = nullptr;
  sighting* seen = nullptr;
  std::size_t room = 0;
  std::size_t count = 0;
  bool full = false;  // the last place was written over: there were more sightings than room

  static sighting look(lv_obj_t* widget) {
    lv_area_t now;
    lv_obj_get_coords(widget, &now);
    return {.at = {lv_tick_get()},
            .where = {now.x1, now.y1, lv_area_get_width(&now), lv_area_get_height(&now)},
            .hidden = lv_obj_is_hidden(widget)};
  }

  static bool same_sight(const sighting& a, const sighting& b) { return a.where == b.where && a.hidden == b.hidden; }

  // Keeps the sighting of the moment if the widget is not where it was last seen.
  void note() {
    const sighting now = look(widget);
    if (count > 0 && same_sight(seen[count - 1], now)) return;
    if (count == room) {
      full = true;
      seen[count - 1] = now;
      return;
    }
    seen[count++] = now;
  }

  // LVGL has laid the screen out and drawn what changed.
  static void refreshed_cb(lv_event_t* e) {
    static_cast<track_core*>(lv_event_get_user_data(e))->note();
  }

  static void deleted_cb(lv_event_t* e) {
    static_cast<track_core*>(lv_event_get_user_data(e))->stop();
  }

  void start(lv_obj_t* of, sighting* into, std::size_t places) {
    widget = of;
    seen = into;
    room = places;
    lv_display_add_event_cb(lv_obj_get_display(widget), &refreshed_cb, LV_EVENT_REFR_READY, this);
    lv_obj_add_event_cb(widget, &deleted_cb, LV_EVENT_DELETE, this);
    note();
  }

  void stop() {
    if (widget == nullptr) return;
    lv_display_remove_event_cb_with_user_data(lv_obj_get_display(widget), &refreshed_cb, this);
    lv_obj_remove_event_cb_with_user_data(widget, &deleted_cb, this);
    widget = nullptr;
  }

  // The step from one sighting to the next that is the longest along x, and along y.
  point longest_step() const {
    point most;
    for (std::size_t i = 1; i < count; ++i) {
      most.x = std::max(most.x, magnitude(seen[i].where.x - seen[i - 1].where.x));
      most.y = std::max(most.y, magnitude(seen[i].where.y - seen[i - 1].where.y));
    }
    return most;
  }

  static std::int32_t magnitude(std::int32_t way) { return way < 0 ? -way : way; }

  // -1, 0 or 1.
  static int sign(std::int32_t way) { return (way > 0) - (way < 0); }

  // Whether the steps along one axis, given by `of`, never turn round.
  bool one_way_along(std::int32_t area::* of) const {
    int way = 0;
    for (std::size_t i = 1; i < count; ++i) {
      const int now = sign(seen[i].where.*of - seen[i - 1].where.*of);
      if (now != 0 && way != 0 && now != way) return false;
      if (now != 0) way = now;
    }
    return true;
  }
};

}  // namespace detail

// The most sightings a track keeps unless it says another number.
inline constexpr std::size_t track_places = 64;

// Follows a widget on the screen: a sighting each time LVGL has drawn and the widget stands
// elsewhere, has another size, or is hidden or shown. Expectations of a scenario read it.
template <std::size_t Places = track_places>
class track {
  static_assert(Places >= 2, "crui::track<Places>: a track keeps at least 2 sightings, where the widget stood first and last");
  std::array<sighting, Places> seen_{};
  detail::track_core core_;

 public:
  explicit track(obj widget)
    pre(widget.raw() != nullptr)
  {
    core_.start(widget.raw(), seen_.data(), Places);
  }

  ~track() { core_.stop(); }
  track(const track&) = delete;
  track& operator=(const track&) = delete;

  // Forgets what it saw and starts from where the widget stands now.
  void restart() {
    core_.count = 0;
    core_.full = false;
    if (core_.widget != nullptr) core_.note();
  }

  std::size_t size() const { return core_.count; }
  const sighting& operator[](std::size_t i) const
    pre(i < size())
  {
    return seen_[i];
  }
  const sighting& first() const
    pre(size() > 0)
  {
    return seen_[0];
  }
  const sighting& last() const
    pre(size() > 0)
  {
    return seen_[core_.count - 1];
  }

  // Whether there were more sightings than places: the last place then holds the newest one.
  bool full() const { return core_.full; }

  // Whether the widget was seen in one place only.
  bool still() const { return core_.count <= 1; }

  // From the first sighting to the last.
  point moved() const
    pre(size() > 0)
  {
    return {last().where.x - first().where.x, last().where.y - first().where.y};
  }

  // The longest step between two sightings, along x and along y: a jump shows here.
  point longest_step() const { return core_.longest_step(); }

  // Whether the widget never turned round, along x and along y.
  bool one_way() const { return core_.one_way_along(&area::x) && core_.one_way_along(&area::y); }
};

template <detail::fixed W>
track(view<W>) -> track<>;

// The widget that a press at `at` would reach on a display, as LVGL's pointer finds it: in the
// layers above the screen first, then on the screen, then below it. An obj that is false where
// nothing takes a press. A scenario follows what is under the finger with it, with no id.
inline obj widget_at(const display& on, point at) {
  lv_point_t where{at.x, at.y};
  lv_display_t* d = on.raw();
  for (lv_obj_t* layer : {lv_display_get_layer_sys(d), lv_display_get_layer_top(d), lv_display_get_screen_active(d),
                          lv_display_get_layer_bottom(d)})
    if (lv_obj_t* found = lv_indev_search_obj(layer, &where); found != nullptr) return obj{found};
  return obj{};
}

namespace detail {

// The front-most label on `o` or below it that shows `text` and can be seen.
inline lv_obj_t* label_with_text(lv_obj_t* o, std::string_view text) {
  for (std::uint32_t i = lv_obj_get_child_count(o); i > 0; --i)
    if (lv_obj_t* found = label_with_text(lv_obj_get_child(o, static_cast<std::int32_t>(i - 1)), text)) return found;
  const bool shows = lv_obj_check_type(o, &lv_label_class) && lv_obj_is_visible(o) && lv_label_get_text(o) == text;
  return shows ? o : nullptr;
}

}  // namespace detail

// The label on a display that shows `text`, the front-most one if several do: in the layers above the
// screen first, then on the screen, then below it. A label counts when the user can see it: it is not
// hidden, nor is what it lies on, and part of it lies inside what it lies on. It does not count what is
// drawn over it. An obj that is false where no label shows the text. A scenario asks it what the user reads,
// and where to tap.
inline obj widget_with_text(const display& on, std::string_view text) {
  lv_display_t* d = on.raw();
  for (lv_obj_t* layer : {lv_display_get_layer_sys(d), lv_display_get_layer_top(d), lv_display_get_screen_active(d),
                          lv_display_get_layer_bottom(d)})
    if (lv_obj_t* found = detail::label_with_text(layer, text)) return obj{found};
  return obj{};
}

// Runs an application whose clock the program moves until the scenario is done: `tick` of time and
// one step, at most `most` times. False if the scenario did not end by then.
inline bool play(application& app, const scenario& s, duration tick, int most) {
  for (int i = 0; i < most && !s.finished(); ++i) {
    app.advance(tick);
    app.step();
  }
  return s.finished();
}

}  // namespace crui
