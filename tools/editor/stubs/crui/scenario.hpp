#pragma once

// Editor stub of crui/scenario.hpp: a test of a program as its user meets it.
//
//   crui::scenario s{"the grid follows", &print};
//   s.step("Move the finger to the left");
//   crui::track seen{tile};
//   s.expect("The tile went left and never back", seen.moved().x < 0 && seen.one_way());
//   s.done();

#include <crui/application.hpp>
#include <crui/display.hpp>
#include <crui/task.hpp>
#include <crui/units.hpp>
#include <crui/view.hpp>

#include <cstddef>
#include <string_view>

namespace crui {

/// The longest line of a scenario's report, in characters: a longer one is cut.
inline constexpr std::size_t longest_scenario_line = 160;

/// How many things a scenario can be told to watch throughout.
inline constexpr std::size_t most_watched = 4;

/// Takes one line of a scenario's report, without a line break.
using scenario_sink = void (*)(std::string_view line);

/// Takes a picture of the screen for the report: the `picture`-th of the scenario called `name`.
using scenario_screenshot = void (*)(std::string_view name, int picture);
using scenario_screencast = void (*)(std::string_view name, int look);

/// What a scenario may be given besides its title: a name, and a screenshot function that shows the screen as each
/// step left it and where an expectation did not hold.
struct scenario_options {
  std::string_view name{};
  scenario_screenshot screenshot = nullptr;
  scenario_screencast screencast = nullptr;
};

/// A test as a task whose steps carry sentences. It says each in a line to `out`.
class scenario {
 public:
  scenario(std::string_view, scenario_sink) {}
  scenario(std::string_view, scenario_sink, scenario_options) {}
  scenario(const scenario&) = delete;
  scenario& operator=(const scenario&) = delete;

  /// What the user does next, in a sentence.
  void step(std::string_view) {}
  /// What the user must see now, in a sentence. Returns `holds`.
  bool expect(std::string_view, bool holds) { return holds; }
  /// A number for the report, such as a delay or the bytes of a heap.
  void measure(std::string_view, long long, std::string_view) {}
  /// The end of the scenario: says the result.
  void throughout(std::string_view, bool (*)()) {}
  void look() {}
  std::size_t watching() const { return 0; }
  void done() {}
  /// The scenario is not run here, and why.
  void skipped(std::string_view) {}
  int steps() const { return 0; }
  bool was_skipped() const { return false; }

  bool finished() const { return false; }
  int passed() const { return 0; }
  int failed() const { return 0; }
  /// Whether it ended and every expectation held.
  bool succeeded() const { return false; }
};

/// Says once, before the scenarios, which program runs and where.
inline void say_run(scenario_sink, std::string_view, std::string_view) {}

/// The time of the application: what its clock says, or what the program advanced it by.
inline duration now() { return {}; }

/// Where a widget stood on the screen at a time.
struct sighting {
  duration at;
  area where;
  bool hidden = false;
  friend constexpr bool operator==(const sighting&, const sighting&) = default;
};

/// The most sightings a track keeps unless it says another number.
inline constexpr std::size_t track_places = 64;

/// Follows a widget on the screen: a sighting each time LVGL has drawn and the widget changed its place, size or hidden.
template <std::size_t Places = track_places>
class track {
  sighting none_{};

 public:
  explicit track(obj) {}
  track(const track&) = delete;
  track& operator=(const track&) = delete;

  /// Forgets what it saw and starts from where the widget stands now.
  void restart() {}
  std::size_t size() const { return 0; }
  const sighting& operator[](std::size_t) const { return none_; }
  const sighting& first() const { return none_; }
  const sighting& last() const { return none_; }
  /// Whether there were more sightings than places.
  bool full() const { return false; }
  /// Whether the widget was seen in one place only.
  bool still() const { return true; }
  /// From the first sighting to the last.
  point moved() const { return {}; }
  /// The longest step between two sightings, along x and along y.
  point longest_step() const { return {}; }
  /// Whether the widget never turned round, along x and along y.
  bool one_way() const { return true; }
};

template <detail::fixed W>
track(view<W>) -> track<>;

/// The widget that a press at `at` would reach on a display; false where nothing takes a press.
inline obj widget_at(const display&, point) { return obj{}; }

/// The front-most label on a display that the user can see and that shows `text`; false where there is none.
inline obj widget_with_text(const display&, std::string_view) { return obj{}; }

/// Where a widget lies on its display, in pixels of the screen.
inline area area_of(obj) { return {}; }

/// The point in the middle of an area, and of a widget: where a finger that taps it goes down.
constexpr point middle(area of) { return {of.x + of.width / 2, of.y + of.height / 2}; }
inline point middle(obj) { return {}; }

/// How long crui::settled waits at most, when it is not told.
inline constexpr duration settles_within{5000};

/// Waits until a display shows what its program has built: no change of the pages of a crui::shown is on its
/// way, and the display has drawn since. True when it settled within `at_most`.
inline task<bool> settled(const display&, duration = settles_within) { __builtin_unreachable(); }

/// Whether a widget is in a state now: crui::has_state<"checked">(box).
template <detail::fixed State>
bool has_state(obj) {
  return false;
}

/// One finger that a scenario moves: a crui::pointer, or anything else that is pressed at a point, moved and let go.
template <class F>
concept scenario_finger = requires(F& finger, point at) {
  finger.press(at);
  finger.move(at);
  finger.release();
};

/// The time between two reads of a scenario's finger.
inline constexpr duration finger_read{10};

/// A short press and its release at one point: a click, where a widget takes clicks.
template <scenario_finger F>
task<> tap(F&, point) {
  __builtin_unreachable();
}

/// A finger that goes down at a point, stays for `held` and leaves.
template <scenario_finger F>
task<> press_and_hold(F&, point, duration) {
  __builtin_unreachable();
}

/// How a finger goes over the screen in one stroke: from where to where, in what time, and how long it rests
/// before it leaves.
struct finger_stroke {
  point from;
  point to;
  duration takes;
  duration rests{};
};

/// A finger that goes down at `from`, moves to `to` in a straight line and leaves, where the clock puts it.
template <scenario_finger F>
task<> drag(F&, finger_stroke) {
  __builtin_unreachable();
}

/// A label whose text holds a character that its font cannot draw, and that character; false when there is none.
struct undrawn {
  obj label;
  char32_t character = 0;
  explicit operator bool() const { return false; }
};

/// The front-most label on a display that the user can see and that holds a character its font cannot draw.
inline undrawn undrawn_text(const display&) { return {}; }

/// Runs an application whose clock the program moves until the scenario is done.
inline bool play(application&, scenario&, duration, int) { return false; }

}  // namespace crui
