#pragma once

// crui::navigator: which screen a program shows, and the screens it goes back to.
//
//   enum class screen { map, timer, message, home };
//   constinit crui::navigator nav{screen::home};   // the screen that is always underneath
//
//   nav.go(screen::timer);        // over the screen that stands
//   nav.back();                   // the screen before; nothing on the home screen
//   nav.home();                   // the first screen; every other one leaves
//   nav.close(screen::message);   // out of the history, wherever it stands
//   nav.replace(screen::map);     // in the place of the screen that stands
//   nav.current();                // the screen that is shown
//
//   constexpr auto window = crui::group(
//       crui::shown(nav, {.back = crui::swipe_from("bottom", tok.layout.edge)},
//                   crui::is<screen::home>(home_ui), crui::is<screen::map>(map_ui), ...));
//
// The history
//
//   - The program never sets the screen, so every screen has a way back, also one that a task or a
//     message opened. The home screen is always at the bottom, and leaves for nothing.
//   - A screen stands in it once. Going to one that is there goes back to it, and the screens over it
//     leave. So the history holds no more screens than the enum names: its room is part of the object,
//     nothing is allocated and nothing overflows.
//   - replace(s) puts `s` where the standing screen is, which leaves: an application that a launcher
//     opens goes back to what lay under the launcher. On the home screen it is go(s), and for a screen
//     that is in the history already it goes back to that one.
//   - close(s) of the screen that stands goes back; of a screen that is not in the history it does
//     nothing. The home screen cannot be closed: that is a contract violation.
//
// What follows it
//
//   - crui::shown(nav, {...}, arms...) shows the page of the current screen. It is the crui::shown of a
//     state (crui/shown.hpp), with its arms, pages and transitions: the direction of a change is the
//     order of the enumerators, not the history, so a screen always comes from the same side.
//   - crui::computed and crui::effect take a navigator as they take a state, and a property follows one
//     through a crui::computed. All of them only read it.
//   - A handler, an effect or a function of .on_left may navigate while a change is being told: whoever
//     is told then reads the newest screen, and each is told of it once.
//
// The way back
//
//   - `.back` names the one gesture that goes back, for every screen: a swipe that starts at an edge.
//     Without it the program does not compile.
//   - The strip along that edge belongs to the library and lies over every page, so no page can take the
//     gesture. It lies where the pages lie: inside the padding of the widget that shows them. A press
//     that starts there reaches no page: a tap does nothing and nothing scrolls. Keep what a finger taps
//     out of the depth of the strip.
//   - On the home screen there is nothing to go back to: the gesture calls `.on_back_at_home`, and
//     without one the strip is out of the way and the home page gets the presses there.
//   - A screen that is left another way says `.no_back_swipe = true` in its arm: the gesture does
//     nothing while it is the current one, the strip still takes the press, and nav.back() goes back.
//
// Cleaning up
//
//   - `.on_left` of an arm, or of crui::page_of, runs when its screen leaves the history: not when
//     another one lies over it, and also when it is closed from under others. It runs before the next
//     frame, before the page of the new screen is built, or at once in crui::settle(). An arm of several
//     screens is left when the last of them leaves. A screen that leaves and comes back before the
//     next frame has not left. It runs while the tree that shows the navigator is mounted, and must not
//     end that tree.
//
// Like all of LVGL, use a navigator from the UI thread only.

#include <crui/detail/missing.hpp>
#include <crui/computed.hpp>
#include <crui/detail/checked.hpp>
#include <crui/detail/deferred.hpp>
#include <crui/detail/enumerators.hpp>
#include <crui/detail/watch.hpp>
#include <crui/shown.hpp>
#include <crui/units.hpp>

#include <lvgl/lvgl.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <meta>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

namespace crui::detail {
// This header is read: see crui/detail/missing.hpp.
template <>
inline constexpr bool included<"crui/navigator.hpp"> = true;

// How many screens the history of a navigator over E can hold; 1 for what is no enum, which the
// navigator refuses with a message.
template <class E>
consteval std::size_t most_screens() {
  if constexpr (std::is_enum_v<E>)
    return std::max<std::size_t>(1, enumerator_count<E>);
  else
    return 1;
}

// Whether `s` is an enumerator: a value that names no screen has no page and no room in the history.
template <class E>
constexpr bool names_a_screen(E s) {
  template for (constexpr auto e : std::define_static_array(std::meta::enumerators_of(^^E)))
    if (s == [:e:]) return true;
  return false;
}

// For crui::shown: the history of a navigator, and the watchers of every change of it.
struct navigator_access;

}  // namespace crui::detail

namespace crui {

// The screen a program shows and the ones it goes back to. See the top of this file.
template <class E>
  requires detail::included<"crui/navigator.hpp">
class navigator<E> {
  static_assert(std::is_enum_v<E>, "crui::navigator takes an enum that names the screens: enum class screen { map, home }; "
                                   "constinit crui::navigator nav{screen::home};");
  friend detail::graph_access;
  friend detail::navigator_access;

  std::array<E, detail::most_screens<E>()> screens_{};  // from the home screen up to the one that stands
  std::size_t count_ = 1;
  mutable detail::watch_list watchers_;  // told when the current screen changes
  mutable detail::watch_list history_;   // told after every change of the history, before the others

 public:
  using value_type = E;

  // `home` is the screen under all others: it is shown first and never leaves.
  constexpr explicit navigator(E home)
    pre(detail::names_a_screen(home))
  {
    detail::keep_checked(detail::names_a_screen(home));
    screens_[0] = home;
  }
  navigator(const navigator&) = delete;
  navigator& operator=(const navigator&) = delete;
  ~navigator() {
    watchers_.detach_all();
    history_.detach_all();
  }

  // The screen that is shown.
  E current() const { return screens_[count_ - 1]; }
  // The same, under the name that a crui::dependency has.
  E get() const { return current(); }

  // Shows `s` over the screen that stands, or goes back to it when it is in the history.
  void go(E s)
    pre(detail::names_a_screen(s))
  {
    arrive(count_, s);
  }

  // Shows the screen before. Nothing on the home screen.
  void back() {
    if (count_ > 1) cut(count_ - 1);
  }

  // Shows the home screen; every other one leaves the history.
  void home() { cut(1); }

  // Shows `s` in the place of the screen that stands, which leaves. On the home screen it is go(s).
  void replace(E s)
    pre(detail::names_a_screen(s))
  {
    arrive(count_ > 1 ? count_ - 1 : count_, s);
  }

  // Takes `s` out of the history, wherever it stands. For the current screen that is back().
  void close(E s)
    pre(detail::names_a_screen(s))
    pre(s != home_screen())
  {
    const std::size_t at = place_of(s);
    if (at == count_) return;
    const E before = current();
    std::shift_left(screens_.begin() + at, screens_.begin() + count_, 1);
    --count_;
    tell(before);
  }

  void set(E) = delete("a crui::navigator is not set, so that every screen has a way back: nav.go(s) shows s over the "
                       "screen that stands, nav.replace(s) in its place");
  navigator& operator=(E) = delete("a crui::navigator is not set, so that every screen has a way back: nav.go(s) shows s over "
                                   "the screen that stands, nav.replace(s) in its place");

 private:
  E home_screen() const { return screens_[0]; }

  // Where `s` stands in the history; `count_` when it is not there.
  std::size_t place_of(E s) const {
    return static_cast<std::size_t>(std::find(screens_.begin(), screens_.begin() + count_, s) - screens_.begin());
  }

  // Leaves `count` screens.
  void cut(std::size_t count) {
    const E before = current();
    count_ = count;
    tell(before);
  }

  // Shows `s` as screen number `at`, or where it stands already. A screen that is not in the history
  // finds room: the enum has a name more than the history has screens.
  void arrive(std::size_t at, E s) {
    const std::size_t there = place_of(s);
    if (there < count_) return cut(there + 1);
    const E before = current();
    screens_[at] = s;
    count_ = at + 1;
    tell(before);
  }

  // The history first: what follows it only takes note. A watcher of the screen may navigate, which
  // tells every watcher the newer screen and ends this walk (detail/watch.hpp).
  void tell(E before) {
    history_.tell();
    if (current() != before) watchers_.tell();
  }

  detail::watch_list& follow() const { return watchers_; }
};

template <class E>
void bind(const navigator<E>&) = delete(
    "crui: a property does not take the screen itself. Say what it shows for each screen with a crui::computed, and bind that: "
    "constinit crui::computed on_the_map{[](screen s) { return s == screen::map; }, nav};, then crui::bind(on_the_map).");

namespace detail {

template <class E>
struct dependency_value<navigator<E>> {
  using type = E;
};
template <class E>
inline constexpr bool is_navigator<navigator<E>> = true;

struct navigator_access {
  template <class E>
  static std::span<const E> screens(const navigator<E>& nav) {
    return {nav.screens_.data(), nav.count_};
  }
  template <class E>
  static watch_list& history(const navigator<E>& nav) {
    return nav.history_;
  }
};

// ---- the gesture -----------------------------------------------------------------------

// An edge of the widget that shows the pages, and the way a finger goes from it.
struct screen_edge {
  std::string_view name;
  lv_dir_t away = LV_DIR_NONE;           // the direction of a swipe that starts there; none: no edge
  lv_align_t where = LV_ALIGN_DEFAULT;  // where the strip lies
  bool lies_across = false;              // it runs from the left to the right
};
inline constexpr screen_edge screen_edges[] = {
    {"left"sv, LV_DIR_RIGHT, LV_ALIGN_LEFT_MID, false},
    {"top"sv, LV_DIR_BOTTOM, LV_ALIGN_TOP_MID, true},
    {"right"sv, LV_DIR_LEFT, LV_ALIGN_RIGHT_MID, false},
    {"bottom"sv, LV_DIR_TOP, LV_ALIGN_BOTTOM_MID, true},
};

struct edge_named {
  screen_edge edge{};

  template <std::size_t N>
  consteval edge_named(const char (&name)[N]) {
    for (const screen_edge& e : screen_edges)
      if (e.name == std::string_view{name, N - 1}) edge = e;
    if (edge.away == LV_DIR_NONE)
      fail("crui::swipe_from has no edge '" + str(std::string_view{name, N - 1}) + "'. Its edges: left, top, right, bottom.");
  }
};

// The gesture that goes back: what crui::swipe_from gives. Without an edge, none is named.
struct edge_swipe {
  screen_edge edge{};
  length depth{};
};

// Whether a strip can be this deep: pixels or a percentage, more than nothing.
consteval bool is_a_depth(length depth) {
  const std::int32_t n = depth.raw();
  return (LV_COORD_IS_PX(n) && n > 0) || (LV_COORD_IS_PCT(n) && n > LV_PCT(0) && n <= LV_PCT(100));
}

// What crui::shown takes beside a navigator.
struct navigator_options {
  std::size_t alive = shown_options{}.alive;
  // The gesture that goes back, for every screen: crui::swipe_from("bottom", tok.layout.edge).
  edge_swipe back{};
  // How the pages come and go, as for a crui::shown of a state.
  transition_spec enter{};
  transition_spec leave{};
  transition_spec enter_back{};
  transition_spec leave_back{};
  // What the gesture does on the home screen, where nothing is before.
  void (*on_back_at_home)() = nullptr;

  constexpr shown_options pages() const {
    return {.alive = alive, .enter = enter, .leave = leave, .enter_back = enter_back, .leave_back = leave_back};
  }
};

// ---- the engine, no template --------------------------------------------------------------

// What a navigator's crui::shown knows at compile time beside its shown_plan.
struct navigated_plan {
  void (*const* left_hooks)();                               // .on_left of each arm with a tree of its own file, or null
  const bool* no_back_swipe;                                 // .no_back_swipe of each arm
  void (*mark)(const void* source, unsigned char* marks);    // marks the arm of each screen in the history
  bool (*at_home)(const void* source);
  void (*back)(const void* source);
  edge_swipe gesture;
  void (*on_back_at_home)();
};

// A mark of an arm: one of its screens has been in the history since the last frame, and one is there now.
inline constexpr unsigned char has_stood = 1;
inline constexpr unsigned char stands_now = 2;

struct navigated_core : shown_core {
  const navigated_plan* history = nullptr;
  lv_obj_t* strip = nullptr;
  std::span<unsigned char> marks;  // one for each arm, in the storage
};

inline void mark_the_screens(navigated_core& c) {
  for (unsigned char& m : c.marks) m &= has_stood;
  c.history->mark(c.plan->source, c.marks.data());
}

inline void run_on_left(const navigated_core& c, std::size_t arm) {
  const page* p = c.plan->pages[arm];
  if (c.history->left_hooks[arm] != nullptr)
    c.history->left_hooks[arm]();
  else if (p != nullptr && p->on_left != nullptr)
    p->on_left();
}

// Runs .on_left of every arm whose last screen left the history. The function may navigate: that marks the
// arms anew and queues this node again, so an arm before `k` gets its turn too.
inline void see_who_left(navigated_core& c) {
  for (std::size_t k = 0; k < c.marks.size(); ++k) {
    if (c.marks[k] != has_stood) continue;
    c.marks[k] = 0;
    run_on_left(c, k);
  }
}

// The strip lies over the pages, where a page built last would lie over it; it is hidden while the gesture
// means nothing.
inline void place_strip(navigated_core& c) {
  const bool idle = c.history->on_back_at_home == nullptr && c.history->at_home(c.plan->source);
  lv_obj_set_hidden(c.strip, idle);
  lv_obj_move_to_index(c.strip, -1);  // the last child is on top
}

// Every change of the history. A screen that comes and goes before the next frame is marked meanwhile, so
// that its .on_left runs.
inline void history_changed(watch_node& w) {
  auto& c = static_cast<navigated_core&>(static_cast<shown_core&>(w));
  mark_the_screens(c);
  defer(c, c.holder);
}

inline void navigated_run(deferred_node& d) {
  auto& c = static_cast<navigated_core&>(static_cast<shown_core&>(d));
  see_who_left(c);
  shown_run(d);
  place_strip(c);
}

inline void strip_swiped_cb(lv_event_t* e) {
  auto& c = *static_cast<navigated_core*>(lv_event_get_user_data(e));
  if (lv_indev_get_gesture_dir(lv_indev_active()) != c.history->gesture.edge.away) return;
  if (const std::size_t arm = c.plan->arm_now(c.plan->source); arm < c.plan->arms && c.history->no_back_swipe[arm]) return;
  if (!c.history->at_home(c.plan->source))
    c.history->back(c.plan->source);
  else if (c.history->on_back_at_home != nullptr)
    c.history->on_back_at_home();  // may end the tree: nothing after this line
}

// The strip takes every press that starts on it: a swipe goes back, and nothing else happens.
inline bool make_strip(navigated_core& c) {
  const edge_swipe& gesture = c.history->gesture;
  c.strip = lv_obj_create(c.holder);
  if (c.strip == nullptr) return false;
  lv_obj_remove_style_all(c.strip);
  lv_obj_set_style_opa(c.strip, LV_OPA_TRANSP, LV_PART_MAIN);  // nothing to see: the pages may slide as pictures
  lv_obj_set_ignore_layout(c.strip, true);
  lv_obj_set_scroll_chain(c.strip, false);    // no widget around the pages scrolls with it
  lv_obj_set_gesture_bubble(c.strip, false);  // LVGL sends a swipe to a widget that keeps it
  const std::int32_t whole = LV_PCT(100);
  const std::int32_t depth = gesture.depth.raw();
  lv_obj_set_size(c.strip, gesture.edge.lies_across ? whole : depth, gesture.edge.lies_across ? depth : whole);
  lv_obj_set_align(c.strip, gesture.edge.where);
  lv_obj_add_event_cb(c.strip, &strip_swiped_cb, LV_EVENT_GESTURE, &c);
  return true;
}

inline bool start_navigated(navigated_core& c, std::span<shown_slot> slots, std::byte* room, watch_list& history) {
  c.changed = &history_changed;
  c.run = &navigated_run;
  mark_the_screens(c);
  if (!start_shown(c, slots, room, history) || !make_strip(c)) return false;
  place_strip(c);
  return true;
}

// ---- the node ------------------------------------------------------------------------

template <class S, class... Arms>
struct navigated_node : shown_node<S, Arms...> {
  using pages = shown_node<S, Arms...>;
  using value_type = pages::value_type;

  edge_swipe back;
  void (*on_back_at_home)();

  template <const auto& Tree, std::size_t... Path>
  static consteval std::string_view back_problem() {
    if (descend<Path...>(Tree).back.edge.away == LV_DIR_NONE)
      return "crui::shown(nav, ...) needs the gesture that goes back, one for every screen: "
             "crui::shown(nav, {.back = crui::swipe_from(\"bottom\", tok.layout.edge)}, ...).";
    return {};
  }

  template <const auto& Tree, std::size_t... Path>
  static void mark(const void* source, unsigned char* marks) {
    for (const value_type s : navigator_access::screens(*static_cast<const S*>(source)))
      if (const std::size_t k = pages::template arm_of<Tree, Path...>(s); k != no_arm) marks[k] = has_stood | stands_now;
  }
  static bool at_home(const void* source) { return navigator_access::screens(*static_cast<const S*>(source)).size() == 1; }
  static void go_back(const void* source) { const_cast<S*>(static_cast<const S*>(source))->back(); }

  template <const auto& Tree, std::size_t... Path>
  struct plans {
    static constexpr std::array<void (*)(), pages::arm_count> left_hooks = []<std::size_t... K>(std::index_sequence<K...>) {
      return std::array<void (*)(), pages::arm_count>{pages::template arm<K, Tree, Path...>().options.on_left...};
    }(std::make_index_sequence<pages::arm_count>{});
    static constexpr std::array<bool, pages::arm_count> no_back_swipe = []<std::size_t... K>(std::index_sequence<K...>) {
      return std::array<bool, pages::arm_count>{pages::template arm<K, Tree, Path...>().options.no_back_swipe...};
    }(std::make_index_sequence<pages::arm_count>{});
    static constexpr navigated_plan plan{left_hooks.data(),
                                         no_back_swipe.data(),
                                         &mark<Tree, Path...>,
                                         &at_home,
                                         &go_back,
                                         descend<Path...>(Tree).back,
                                         descend<Path...>(Tree).on_back_at_home};
  };

  template <const auto& Tree, std::size_t... Path>
  struct storage : navigated_core {
    using parts = pages::template parts<Tree, Path...>;
    static constexpr std::size_t alive = descend<Path...>(Tree).options.alive;
    std::array<shown_slot, alive> places{};
    std::array<unsigned char, pages::arm_count> seen{};
    alignas(parts::slot[1]) std::byte room[std::max<std::size_t>(1, parts::slot[0] * alive)];

    storage() = default;
    storage(const storage&) = delete;
    storage& operator=(const storage&) = delete;
    ~storage() { stop_shown(*this); }
  };

  template <const auto& Tree, std::size_t... Path>
  static lv_obj_t* build(lv_obj_t* parent, build_state& st) {
    static_assert(back_problem<Tree, Path...>().empty(), back_problem<Tree, Path...>());
    static_assert(pages::template options_problem<Tree, Path...>().empty(), pages::template options_problem<Tree, Path...>());
    static_assert(pages::template tree_problem<Tree, Path...>().empty(), pages::template tree_problem<Tree, Path...>());
    if constexpr (back_problem<Tree, Path...>().empty()) {
      auto& s = storage_of<Tree, Path...>(st);
      s.plan = &pages::template parts<Tree, Path...>::plan;
      s.history = &plans<Tree, Path...>::plan;
      s.marks = s.seen;
      s.holder = parent;
      if (!start_navigated(s, s.places, s.room, navigator_access::history(*descend<Path...>(Tree).source))) st.ok = false;
    }
    return parent;
  }
};

template <class S, class... Arms>
inline constexpr bool is_structural<navigated_node<S, Arms...>> = true;
template <class S, class... Arms>
inline constexpr bool sole_child<navigated_node<S, Arms...>> = true;

}  // namespace detail

// The gesture that goes back: a swipe that starts within `depth` of an edge of the widget that shows
// the pages, "left", "top", "right" or "bottom", and goes away from it.
consteval detail::edge_swipe swipe_from(detail::edge_named edge, length depth) {
  if (!detail::is_a_depth(depth))
    detail::fail("crui::swipe_from: the depth of the edge is more than nothing: crui::swipe_from(\"bottom\", 24 * crui::px).");
  return {edge.edge, depth};
}

// Shows the page of the current screen of `nav`: see the top of this file.
//   crui::shown(nav, {.back = crui::swipe_from("bottom", tok.layout.edge), .enter = from_below, .leave = to_above},
//               crui::is<screen::home>(home_ui), crui::is<screen::map>(map_ui))
template <class E, class... A>
constexpr auto shown(navigator<E>& nav, const detail::navigator_options& options, const A&... arms) {
  static_assert(detail::shown_problem<E, A...>().empty(), detail::shown_problem<E, A...>());
  return detail::navigated_node<navigator<E>, A...>{{&nav, options.pages(), {arms...}}, options.back, options.on_back_at_home};
}
template <class E, class... A>
void shown(const navigator<E>&, const A&...) = delete(
    "crui::shown(nav, ...) needs the gesture that goes back, one for every screen: "
    "crui::shown(nav, {.back = crui::swipe_from(\"bottom\", tok.layout.edge)}, ...).");

}  // namespace crui
