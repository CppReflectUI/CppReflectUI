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
//   JOURNEY <name>             the scenario's name in the program's list of journeys, after SCENARIO
//   SCREEN <number> <why>      a picture of the screen: `step` for what the step left, `failure`
//   SKIPPED <reason>           the scenario is not run here
//   RUN <commit> <place>       once, before the scenarios: what runs, and where
//
// A scenario given a screenshot function (crui::scenario_options) shows the screen as each step left it and where an
// expectation did not hold, so that a report is evidence and not a claim.
//
// What must hold at every step is said once, s.throughout(sentence, &check): crui::play looks after each
// step, and the scenario says at its end whether it held all the way. crui::undrawn_text(display) is made
// for it: the text on the screen that holds a character its font cannot draw.
//
// A scenario and a track are not copied or moved, and allocate nothing. A track must not outlive
// the display of its widget; it stops when its widget is deleted.

#include "application.hpp"
#include "detail/deferred.hpp"
#include "detail/moving_pages.hpp"
#include "display.hpp"
#include "style.hpp"
#include "task.hpp"
#include "units.hpp"
#include "view.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string_view>

namespace crui {

// Takes one line of a scenario's report, without a line break.
using scenario_sink = void (*)(std::string_view line);

// The longest line of a scenario's report, in characters: a longer one is cut.
inline constexpr std::size_t longest_scenario_line = 160;

// How many things a scenario can be told to watch throughout.
inline constexpr std::size_t most_watched = 4;

// Takes a picture of the screen for the report: the `picture`-th of the scenario called `name`, counted from 1.
// The platform's part: a host writes the frame its display drew into as a file, a device keeps its screen and
// sends it after the scenario. It must leave the program as it found it (draw nothing, take nothing from
// LVGL's heap, let no time pass), or a scenario with screenshots is another scenario.
using scenario_screenshot = void (*)(std::string_view name, int picture);

// Keeps the screen for a screencast of the scenario called `name`: called at each look() with the look's
// number, counted from 1. A host keeps the frame its display drew when it differs from the one before.
using scenario_screencast = void (*)(std::string_view name, int look);

// What a scenario may be given besides its title.
struct scenario_options {
  // The scenario's name, which joins its run to the list of a program's journeys: an identifier such as
  // launcher_pull. It must outlive the scenario, as the title must.
  std::string_view name{};
  // With it, the scenario shows the screen as each step left it and where an expectation did not hold.
  // A scenario that takes screenshots has a name: they are known by it.
  scenario_screenshot screenshot = nullptr;
  // Called at each look() with the look's number, counted from 1: for a host that keeps every frame its
  // display drew, to show the whole scenario as it moved. It must leave the
  // program as a screenshot does. A scenario that is given it has a name.
  scenario_screencast screencast = nullptr;
};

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
  // Something that must hold at every step, and whether it ever did not.
  struct watched {
    std::string_view sentence;
    bool (*holds)() = nullptr;
    bool broke = false;
  };

  std::string_view name_;
  scenario_sink out_ = nullptr;
  int step_ = 0;
  int passed_ = 0;
  int failed_ = 0;
  bool done_ = false;
  std::array<watched, most_watched> watched_{};
  std::size_t watching_ = 0;
  scenario_options with_{};
  int looks_ = 0;
  int pictures_ = 0;
  bool shown_   = false;  // a picture was taken, and look() was not called since
  std::uint32_t shown_at_ = 0;  // LVGL's clock at the newest picture
  bool skipped_ = false;

  // Shows the screen as it stands, if the scenario takes screenshots, and says which picture it is and why it was
  // taken: `step` for what a step left, `failure` for what did not hold. What a step left is not shown a
  // second time when nothing ran since the newest picture; what did not hold always has its picture.
  void show(std::string_view why, bool again = false) {
    if (with_.screenshot == nullptr || (still_shown() && !again)) return;
    with_.screenshot(with_.name, ++pictures_);
    shown_    = true;
    shown_at_ = lv_tick_get();  // after the screenshot: a device takes the time of sending one off the clock
    out_((detail::report_line{} << "SCREEN " << pictures_ << " " << why).text());
  }

  // Whether the newest picture is of the screen as it stands: the application has not run since, which a
  // program says with look() and the clock says where the scenario is awaited with no look, as on a device.
  bool still_shown() const { return shown_ && lv_tick_get() == shown_at_; }

 public:
  // Says the scenario's name. `name` must outlive the scenario (a literal does); a sentence is read
  // only during the call that takes it.
  scenario(std::string_view name, scenario_sink out)
    pre(out != nullptr)
      : name_(name), out_(out) {
    out_((detail::report_line{} << "SCENARIO " << name_).text());
  }

  // The same, with what the options give it. After the title it says the name, when it has one.
  scenario(std::string_view title, scenario_sink out, scenario_options with)
    pre(out != nullptr)
    pre(with.screenshot == nullptr || !with.name.empty())
    pre(with.screencast == nullptr || !with.name.empty())
      : scenario(title, out) {
    with_ = with;
    if (!with_.name.empty()) out_((detail::report_line{} << "JOURNEY " << with_.name).text());
  }

  scenario(const scenario&) = delete;
  scenario& operator=(const scenario&) = delete;

  // What the user does next, in a sentence.
  void step(std::string_view sentence) {
    if (step_ > 0) show("step");  // what the step before left on the screen
    out_((detail::report_line{} << "STEP " << ++step_ << " " << sentence).text());
  }

  // What the user must see now, in a sentence. Returns `holds`.
  bool expect(std::string_view sentence, bool holds) {
    ++(holds ? passed_ : failed_);
    out_((detail::report_line{} << (holds ? "PASS " : "FAIL ") << sentence).text());
    if (!holds) show("failure", true);
    return holds;
  }

  // A number for the report, such as a delay or the bytes of a heap.
  void measure(std::string_view name, long long value, std::string_view unit) {
    out_((detail::report_line{} << "MEASURE " << name << " " << value << " " << unit).text());
  }

  // What must hold at every step, in a sentence, and the function that says whether it holds now. The
  // scenario asks it at each look() and says once, at its end, whether it held all the way. `sentence` must
  // outlive the scenario, as its name must.
  void throughout(std::string_view sentence, bool (*holds)())
    pre(holds != nullptr)
    pre(watching() < most_watched) {
    watched_[watching_++] = {.sentence = sentence, .holds = holds};
  }

  // Asks what is watched throughout. crui::play does after each step; a program on a device does where it
  // steps its application.
  void look() {
    shown_ = false;  // the application has run since the newest picture
    if (with_.screencast != nullptr) with_.screencast(with_.name, ++looks_);
    for (std::size_t i = 0; i < watching_; ++i)
      if (!watched_[i].broke) watched_[i].broke = !watched_[i].holds();
  }

  std::size_t watching() const { return watching_; }

  // The end of the scenario: looks once more, says what held throughout, and says the result.
  void done() {
    if (step_ > 0) show("step");  // what the last step left on the screen
    look();
    for (std::size_t i = 0; i < watching_; ++i) expect(watched_[i].sentence, !watched_[i].broke);
    done_ = true;
    out_((detail::report_line{} << "RESULT " << name_ << " " << passed_ << " passed " << failed_ << " failed").text());
  }

  // The scenario is not run here, and why: said in place of its steps, with a result of nothing.
  void skipped(std::string_view reason)
    pre(steps() == 0) {
    out_((detail::report_line{} << "SKIPPED " << reason).text());
    skipped_ = true;
    done_    = true;
    out_((detail::report_line{} << "RESULT " << name_ << " 0 passed 0 failed").text());
  }

  int steps() const { return step_; }
  bool was_skipped() const { return skipped_; }
  bool finished() const { return done_; }
  int passed() const { return passed_; }
  int failed() const { return failed_; }

  // Whether it ended and every expectation held.
  bool succeeded() const { return done_ && failed_ == 0; }
};

// Says once, before the scenarios, which program runs and where: the commit it was built from, with a `+`
// after it when files had changed, and the place, `desk` or the name of a board.
inline void say_run(scenario_sink out, std::string_view commit, std::string_view place)
  pre(out != nullptr) {
  out((detail::report_line{} << "RUN " << commit << " " << place).text());
}

// The time of the application: what its clock says, or what the program advanced it by. A sighting carries
// it, and a scenario that moves a finger at a speed reads it, so that the finger is as fast on a device,
// where a wait lasts as long as a frame, as on a host.
inline duration now() { return {lv_tick_get()}; }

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

namespace detail {

// UTF-8: a byte below `two_bytes` is a character of its own, and a lead byte says how many bytes follow it.
inline constexpr unsigned char two_bytes = 0xc0, three_bytes = 0xe0, four_bytes = 0xf0;
inline constexpr unsigned bits_of_a_following_byte = 6, following_byte = 0x3f, lead_of_two = 0x1f;

struct read_character {
  std::uint32_t character;
  std::size_t bytes;
};

inline std::size_t bytes_of(unsigned char lead) {
  if (lead < two_bytes) return 1;  // also a following byte that stands alone
  return lead < three_bytes ? 2 : lead < four_bytes ? 3 : 4;
}

// The character that `text` starts with. Bytes that are no UTF-8 are read as one character each.
inline read_character first_character(std::string_view text) {
  const auto lead = static_cast<unsigned char>(text.front());
  const std::size_t bytes = bytes_of(lead);
  if (bytes == 1 || bytes > text.size()) return {lead, 1};
  std::uint32_t character = lead & (lead_of_two >> (bytes - 2));
  for (std::size_t i = 1; i < bytes; ++i)
    character = character << bits_of_a_following_byte | (static_cast<unsigned char>(text[i]) & following_byte);
  return {character, bytes};
}

// The first character of `text` that `font` and the fonts it falls back to have no glyph for, 0 when they
// have all. A line break is drawn by no glyph.
inline std::uint32_t character_without_glyph(const lv_font_t* font, std::string_view text) {
  while (!text.empty()) {
    const read_character next = first_character(text);
    text.remove_prefix(next.bytes);
    lv_font_glyph_dsc_t glyph{};
    const bool breaks = next.character == '\n' || next.character == '\r';
    if (!breaks && !lv_font_get_glyph_dsc(font, &glyph, next.character, 0)) return next.character;
  }
  return 0;
}

struct undrawn_label {
  lv_obj_t* label = nullptr;
  std::uint32_t character = 0;
};

// The front-most label on `o` or below it that can be seen and has a character with no glyph.
inline undrawn_label undrawn_on(lv_obj_t* o) {
  for (std::uint32_t i = lv_obj_get_child_count(o); i > 0; --i)
    if (const undrawn_label found = undrawn_on(lv_obj_get_child(o, static_cast<std::int32_t>(i - 1))); found.label) return found;
  if (!lv_obj_check_type(o, &lv_label_class) || !lv_obj_is_visible(o)) return {};
  const std::uint32_t character = character_without_glyph(lv_obj_get_style_text_font(o, LV_PART_MAIN), lv_label_get_text(o));
  return character != 0 ? undrawn_label{o, character} : undrawn_label{};
}

}  // namespace detail

// A text that the user cannot read whole: the label, and the first character of its text that its font has no
// glyph for. LVGL draws an empty box for such a character, or nothing. False when there is none.
struct undrawn {
  obj label;
  char32_t character = 0;

  explicit operator bool() const { return static_cast<bool>(label); }
};

// The front-most label on a display that the user can see and whose text holds a character that its font,
// and the fonts that one falls back to, cannot draw: in the layers above the screen first, then on the
// screen, then below it. False when every label can be drawn whole. It reads labels only; a scenario
// watches it throughout, so that no page it passes shows a box.
inline undrawn undrawn_text(const display& on) {
  lv_display_t* d = on.raw();
  for (lv_obj_t* layer : {lv_display_get_layer_sys(d), lv_display_get_layer_top(d), lv_display_get_screen_active(d),
                          lv_display_get_layer_bottom(d)})
    if (const detail::undrawn_label found = detail::undrawn_on(layer); found.label) return {obj{found.label}, char32_t{found.character}};
  return {};
}

// Where a widget lies on its display, in pixels of the screen. A scenario reads where to put a finger from it,
// and what the widget covers.
inline area area_of(obj widget) pre(static_cast<bool>(widget)) {
  lv_area_t where;
  lv_obj_get_coords(widget.raw(), &where);
  return {where.x1, where.y1, lv_area_get_width(&where), lv_area_get_height(&where)};
}

// The point in the middle of an area, and of a widget: where a finger that taps it goes down. A press there
// reaches the front-most widget that takes presses at that point, which is another one when something that
// takes presses lies over the widget's middle: `crui::widget_at` says which.
constexpr point middle(area of) { return {of.x + of.width / 2, of.y + of.height / 2}; }
inline point middle(obj widget) pre(static_cast<bool>(widget)) { return middle(area_of(widget)); }

namespace detail {

template <class State = lv_state_t>
consteval lv_state_t state_to_read(std::string_view text) {
  if (const auto state = selector_named<State>(text)) return static_cast<lv_state_t>(*state);
  fail("crui::has_state: widgets have no state " + quoted<State>(text) + ". The states: " + selector_names<State>() +
       ". Name one of them: crui::has_state<\"checked\">(widget).");
}

// One function for every state, so that its precondition is one record in a program.
inline bool is_in_state(obj widget, lv_state_t state) pre(static_cast<bool>(widget)) {
  return lv_obj_has_state(widget.raw(), state);
}

}  // namespace detail

// Whether a widget is in a state now, named as a style names it: crui::has_state<"checked">(box),
// crui::has_state<"disabled">(button). A scenario asks it what the user sees of a switch or a greyed button.
template <detail::fixed State>
bool has_state(obj widget) {
  static constexpr lv_state_t state = detail::state_to_read<>(State.sv());
  return detail::is_in_state(widget, state);
}

namespace detail {

// Whether a change of the pages is on its way: work waits for a display's next refresh, or a page of a
// crui::shown enters or leaves.
inline bool pages_change() { return !deferred().empty() || pages_moving() != 0; }

// The second refresh after a change holds all that was asked for before the first one ended.
inline constexpr int refreshes_that_hold_every_change = 2;

// Hears the refreshes of a display while a task waits for it to settle: `ended` counts those that ended with no
// change of the pages on its way, `at` is the tick at which the newest one did, and `asked` says that a redraw was
// asked for that no refresh has taken up since, so what that one shows is old. `deaf` says that LVGL had no memory
// for one of the handlers. It lives in the frame of that task, and takes itself off.
struct settled_refresh {
  lv_display_t* on;
  std::optional<std::uint32_t> at{};
  int ended = 0;
  bool asked = false;
  bool deaf = false;
  std::uint32_t work_run = deferred().ran();

  explicit settled_refresh(lv_display_t* d) : on(d) {
    // LVGL sends REFR_REQUEST for a redraw that is asked for. Not INVALIDATE_AREA: LVGL also sends that while it
    // draws, to have the height of its band rounded, and no redraw is asked for then.
    for (const lv_event_code_t code : {LV_EVENT_REFR_REQUEST, LV_EVENT_REFR_START, LV_EVENT_RENDER_START, LV_EVENT_REFR_READY}) {
      deaf = lv_display_add_event_cb(on, &heard_cb, code, this) == nullptr || deaf;
    }
  }
  settled_refresh(const settled_refresh&) = delete;
  settled_refresh& operator=(const settled_refresh&) = delete;
  ~settled_refresh() { lv_display_remove_event_cb_with_user_data(on, &heard_cb, this); }

  static void heard_cb(lv_event_t* e) {
    auto& self = *static_cast<settled_refresh*>(lv_event_get_user_data(e));
    const lv_event_code_t code = lv_event_get_code(e);
    self.forget_what_is_old();  // a switch that ran as this refresh started is in its frame
    if (code != LV_EVENT_REFR_READY) {
      self.asked = code == LV_EVENT_REFR_REQUEST;  // a frame that starts, and draws, takes up what was asked
    } else if (!pages_change()) {
      // A slide can end between this refresh and the next step: a frame drawn on the way must not count.
      self.at = lv_tick_get(), ++self.ended;
    }
  }

  // Forgets what was heard when page work has run since: a switch can run from start to end between two looks,
  // and a slide starts with such work.
  void forget_what_is_old() {
    if (const std::uint32_t run = deferred().ran(); run != work_run) work_run = run, at.reset(), ended = 0;
  }

  // A frame that was heard shows what was asked for, or enough have been: an animation that never ends asks
  // again after every frame.
  bool shows_the_changes() const { return at && (!asked || ended >= refreshes_that_hold_every_change); }
};

// The shortest sleep: it ends at the program's next step.
inline constexpr duration until_the_next_step{1};

// That sleep, saying whether it waited: without memory for its timer a sleep does not wait, and a loop that asked
// again at once would hold the program for ever.
struct step_sleep : sleep_source {
  bool waited = false;

  step_sleep() : sleep_source{until_the_next_step.ms} {}
  bool arm(void (*done_fn)(void*), void* done_context, task_promise_base* owner) noexcept {
    waited = sleep_source::arm(done_fn, done_context, owner);
    return waited;
  }
  bool value() const noexcept { return waited; }
};

// Whether nothing is marked to draw on a display: LVGL pauses the timer of its refresh until something is. The
// timer is paused while a refresh runs too, so the answer holds only between the program's steps.
inline bool draws_nothing(lv_display_t* d) { return lv_timer_get_paused(lv_display_get_refr_timer(d)); }

// The wait of crui::settled, on LVGL's display. It takes one step at least: a task that was woken from inside a
// refresh would otherwise take the frame before it for the frame of that refresh.
inline task<bool> settled_display(lv_display_t* d, duration at_most) {
  settled_refresh heard{d};
  const std::uint32_t began = lv_tick_get();
  if (heard.deaf) co_return false;  // not in the condition below: GCC 16.2 would sleep there all the same
  while (co_await step_sleep{}) {
    heard.forget_what_is_old();  // page work of another display, or after this one's frame, calls no handler here
    if (!pages_change() && (draws_nothing(d) || heard.shows_the_changes())) {
      // A refresh counts by the time it ended; a display that had nothing left to draw needed no refresh.
      co_return (heard.at ? *heard.at - began : lv_tick_elaps(began)) <= at_most.ms;
    }
    if (lv_tick_elaps(began) >= at_most.ms) co_return false;
  }
  co_return false;
}

}  // namespace detail

// How long crui::settled waits at most, when it is not told: far past a change of the pages on a slow device.
inline constexpr duration settles_within{5000};

// Waits until a display shows what its program has built: no change of the pages of a crui::shown is on its way,
// and the display has drawn since, so a panel that takes whole frames has the frame. On a display at rest it ends
// at the program's next step. How long a page takes to come depends on the device (it is built, pictures of the
// pages are taken, a whole screen is drawn), so a scenario waits for this before it compares what the screen shows.
// What the program times itself, such as a button that fades back, a scenario sleeps through as before, and it
// sleeps before this wait too: a finger's press that LVGL has not read yet has changed nothing. True when the
// display settled within `at_most`; false when it did not, or when LVGL has no memory to wait with, and the
// scenario's next expectation says what is wrong. As every task, this one is empty when LVGL has no memory for its
// frame, and an empty task is checked, not awaited. The display must outlive the task.
//
// What is on the panel then: all that the program asked to be drawn up to the end of the first frame after its
// changes, also what a handler of that end asked for. What a handler of a later frame asks for is another change,
// and is not waited for; neither is the next frame of an animation, which would never end.
inline task<bool> settled(const display& on, duration at_most = settles_within) {
  return detail::settled_display(on.raw(), at_most);
}

// One finger that a scenario moves: a crui::pointer, or anything else that is pressed at a point, moved and let go.
template <class F>
concept scenario_finger = requires(F& finger, point at) {
  finger.press(at);
  finger.move(at);
  finger.release();
};

// The time between two reads of a scenario's finger: a hundred reads a second, more than a display has frames.
// The application steps at least once in it, so each read reaches the program before the next.
inline constexpr duration finger_read{10};

// A short press and its release at one point: a click, where a widget takes clicks. It ends as the finger
// leaves; what the program does then (a page that slides, a button that fades back) the scenario waits for.
// The finger must outlive the task.
template <scenario_finger F>
task<> tap(F& finger, point at) {
  finger.press(at);
  co_await sleep(finger_read);
  finger.release();
}

// A finger that goes down at a point, stays for `held` and leaves: a long press when `held` is past the
// pointer's `long_press`, a crui::hold that completes when it is past the hold's time.
template <scenario_finger F>
task<> press_and_hold(F& finger, point at, duration held) {
  finger.press(at);
  co_await sleep(held);
  finger.release();
}

// How a finger goes over the screen in one stroke.
struct finger_stroke {
  point from;
  point to;
  duration takes;   // from the first move to the last: the way and this time are the finger's speed
  duration rests{}; // how long it stays at `to` before it leaves: a finger that rested leaves with no speed
};

namespace detail {

// Where the finger of a stroke is `gone` after its first move: on the line from `from` to `to`, as far as the
// time says, and at `to` from `takes` on.
constexpr point on_the_way(const finger_stroke& way, duration gone) {
  if (gone.ms >= way.takes.ms) return way.to;
  const auto part = [&](std::int32_t from, std::int32_t to) {
    return from + static_cast<std::int32_t>(std::int64_t{to - from} * gone.ms / way.takes.ms);
  };
  return {part(way.from.x, way.to.x), part(way.from.y, way.to.y)};
}

}  // namespace detail

// A finger that goes down at `from`, moves to `to` in a straight line and leaves: a swipe, a drag, a flick. The
// finger stands where the application's clock says it is, so it goes the same way in the same time on a host
// that steps its clock and on a device whose frame is longer than a read: there in fewer moves. It leaves one
// read after its last move. The finger must outlive the task.
template <scenario_finger F>
task<> drag(F& finger, finger_stroke way) {
  const std::uint32_t began = now().ms;
  finger.press(way.from);
  for (duration gone{}; gone.ms < way.takes.ms || gone.ms == 0;) {
    co_await sleep(finger_read);
    gone = {now().ms - began};
    finger.move(detail::on_the_way(way, gone));
  }
  // One read at its last place, so that the program has read the move before the finger leaves.
  co_await sleep(finger_read);
  if (way.rests.ms != 0) co_await sleep(way.rests);
  finger.release();
}

// Runs an application whose clock the program moves until the scenario is done: `tick` of time, one step
// and a look at what the scenario watches throughout, at most `most` times. False if the scenario did not
// end by then.
inline bool play(application& app, scenario& s, duration tick, int most) {
  for (int i = 0; i < most && !s.finished(); ++i) {
    app.advance(tick);
    app.step();
    s.look();
  }
  return s.finished();
}

}  // namespace crui
