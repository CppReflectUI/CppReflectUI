// crui::navigator: the history and its rules, what follows it, the pages of its crui::shown, the gesture that
// goes back, and .on_left. The last test walks at random and compares every step with a model.
#include <crui/crui.hpp>
#include <crui/navigator.hpp>
#include <crui/pointer.hpp>

#include "check.hpp"
#include "full_heap.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {

using namespace crui::units;

constexpr std::int32_t width = 320;
constexpr std::int32_t height = 240;
constexpr std::int32_t depth = 24;  // of the strip along an edge
constexpr int slide_ms = 100;
constexpr int step_ms = 10;
constexpr int steps_past_a_slide = 3 * slide_ms / step_ms;

enum class screen { map, timer, message, torch, about, home };
constinit crui::navigator nav{screen::home};
static_assert(std::is_same_v<decltype(nav), crui::navigator<screen>>);
static_assert(crui::dependency<crui::navigator<screen>>);
static_assert(std::is_same_v<decltype(nav.current()), screen>);

// Nothing outside the history changes the screen.
template <class N>
concept can_be_set = requires(N& n, screen s) { n.set(s); } || requires(N& n, screen s) { n = s; } ||
                     requires(N& n) { crui::bind(n); };
static_assert(!can_be_set<crui::navigator<screen>>);

// Only an enumerator names a screen, also one below them all.
static_assert(crui::detail::names_a_screen(screen::map) && !crui::detail::names_a_screen(static_cast<screen>(-1)));

// A strip is as deep as a length says, up to the whole page.
static_assert(crui::detail::is_a_depth(1 * px) && !crui::detail::is_a_depth(0 * px) && !crui::detail::is_a_depth(-1 * px));
static_assert(crui::detail::is_a_depth(1 * pct) && crui::detail::is_a_depth(100 * pct));
static_assert(!crui::detail::is_a_depth(0 * pct) && !crui::detail::is_a_depth(101 * pct) && !crui::detail::is_a_depth(crui::size_content));
// Nor is a number of pixels whose bits LVGL reads as a percentage below zero.
static_assert(!crui::detail::is_a_depth(crui::length::px(-1'610'612'736)));

// ---- the history alone --------------------------------------------------------------

void a_screen_opens_over_the_one_that_stands() {
  crui::navigator n{screen::home};
  check(n.current() == screen::home);
  n.go(screen::map);
  n.go(screen::timer);
  check(n.current() == screen::timer && n.get() == screen::timer);
  n.back();
  check(n.current() == screen::map);
  n.back();
  check(n.current() == screen::home);
  n.back();  // nothing is before the home screen
  check(n.current() == screen::home);
}

void a_screen_that_is_there_is_gone_back_to() {
  crui::navigator n{screen::home};
  n.go(screen::map);
  n.go(screen::timer);
  n.go(screen::message);
  n.go(screen::map);
  check(n.current() == screen::map);
  n.back();
  check(n.current() == screen::home);
  n.go(screen::home);
  check(n.current() == screen::home);
  n.back();
  check(n.current() == screen::home);
}

void home_leaves_every_other_screen() {
  crui::navigator n{screen::home};
  n.go(screen::map);
  n.go(screen::timer);
  n.home();
  check(n.current() == screen::home);
  n.go(screen::about);
  n.back();
  check(n.current() == screen::home);
}

void a_screen_takes_the_place_of_another() {
  crui::navigator n{screen::home};
  n.replace(screen::map);  // the home screen stays underneath
  check(n.current() == screen::map);
  n.replace(screen::timer);
  check(n.current() == screen::timer);
  n.back();
  check(n.current() == screen::home);
  n.go(screen::map);
  n.go(screen::timer);
  n.go(screen::about);
  n.replace(screen::map);  // it is there: what lies over it leaves
  check(n.current() == screen::map);
  n.replace(screen::map);
  check(n.current() == screen::map);
  n.replace(screen::home);
  check(n.current() == screen::home);
}

void a_screen_closes_wherever_it_stands() {
  crui::navigator n{screen::home};
  n.go(screen::map);
  n.go(screen::message);
  n.go(screen::timer);
  n.close(screen::message);
  check(n.current() == screen::timer);
  n.close(screen::about);  // not in the history
  check(n.current() == screen::timer);
  n.back();
  check(n.current() == screen::map);
  n.close(screen::map);
  check(n.current() == screen::home);
}

void every_screen_finds_room() {
  crui::navigator n{screen::home};
  for (const screen s : {screen::map, screen::timer, screen::message, screen::torch, screen::about}) n.go(s);
  for (const screen s : {screen::about, screen::torch, screen::message, screen::timer, screen::map}) {
    check(n.current() == s);
    n.back();
  }
  check(n.current() == screen::home);
}

// ---- what follows it -----------------------------------------------------------------

std::vector<screen> told;
constinit crui::computed on_the_map{[](screen s) { return s == screen::map; }, nav};
constexpr auto hint = crui::group(crui::label({.id = "hint", .hidden = crui::bind(on_the_map)}));
void a_follower_reads_the_screen(crui::obj on) {
  crui::navigator<screen>& n = nav;
  crui::effect log{[](screen s) { told.push_back(s); }, n};
  log.start();
  auto w = crui::mount<hint>(on);
  const auto hidden = [&] { return lv_obj_is_hidden(w->get<"hint">().raw()); };
  check(!hidden());
  check(told == std::vector{screen::home});
  n.go(screen::map);
  check(hidden());
  n.go(screen::timer);
  check(!hidden());
  n.close(screen::map);  // the screen that stands is the same: nobody is told
  n.go(screen::timer);
  check((told == std::vector{screen::home, screen::map, screen::timer}));
  n.back();
  check(told.back() == screen::home && told.size() == 4);
}

// A watcher that navigates while it is told: the ones after it are told once, of the newest screen, and the
// watcher itself is told of its own change.
void a_watcher_may_navigate() {
  constinit static crui::navigator n{screen::home};
  told.clear();
  crui::effect leave_the_map{[](screen s) {
                               if (s == screen::map) n.replace(screen::timer);
                               if (s == screen::message) n.close(screen::message);
                             },
                             n};
  crui::effect log{[](screen s) { told.push_back(s); }, n};
  leave_the_map.start();
  log.start();
  told.clear();
  n.go(screen::map);
  check(told == std::vector{screen::timer});
  n.back();
  check((told == std::vector{screen::timer, screen::home}));
  n.go(screen::message);
  check(n.current() == screen::home);
  n.back();
  check(n.current() == screen::home);
}

// A navigator that goes before its followers lets them go.
void a_navigator_ends_before_its_followers() {
  told.clear();
  alignas(crui::navigator<screen>) std::byte room[sizeof(crui::navigator<screen>)];
  auto* n = ::new (static_cast<void*>(room)) crui::navigator{screen::home};
  crui::effect log{[](screen s) { told.push_back(s); }, *n};
  log.start();
  std::destroy_at(n);
  std::ranges::fill(room, std::byte{0xa5});  // the effect reads nothing of it when it ends
}

// ---- the pages --------------------------------------------------------------------------

std::string left;  // a letter for each .on_left that ran
int home_swipes = 0;
int clicks = 0;
void count_swipe(crui::swipe) { ++home_swipes; }
void count_click() { ++clicks; }

template <class Handler>
constexpr auto page_with(const char* text, Handler swiped) {
  return crui::column({.scroll_dir = "none", .size = {width * px, height * px}, .on_clicked = &count_click, .on_swiped = swiped},
                      crui::label({.text = text}));
}
constexpr auto map_ui = page_with("map", &count_swipe);
// A page that scrolls up and down as far as the edge: it would take every swipe that starts on it.
constexpr auto timer_ui = crui::column({.scroll_dir = "ver", .size = {width * px, height * px}}, crui::label({.text = "timer"}),
                                       crui::box({.id = "tall", .size = {width * px, 3 * height * px}}));
constexpr auto message_ui = page_with("message", &count_swipe);
constexpr auto torch_ui = page_with("torch", &count_swipe);
constexpr auto about_ui = page_with("about", &count_swipe);
constexpr auto home_ui = page_with("home", &count_swipe);

void map_left() { left += 'm'; }
void message_left() { left += 'x'; }
void torch_left() { left += 't'; }

constexpr crui::page torch_page = crui::page_of<torch_ui, {.on_left = &torch_left}>;

constexpr auto from_below = crui::transition({.y = {height * px, 0 * px}}, slide_ms * ms);
constexpr auto to_above = crui::transition({.y = {0 * px, -height * px}}, slide_ms * ms);
constexpr auto from_above = crui::transition({.y = {-height * px, 0 * px}}, slide_ms * ms);
constexpr auto to_below = crui::transition({.y = {0 * px, height * px}}, slide_ms * ms);

int at_home_calls = 0;
void at_home() { ++at_home_calls; }

constexpr auto window = crui::group(
    {.size = {width * px, height * px}},
    crui::shown(nav,
                {.back = crui::swipe_from("bottom", depth * px),
                 .enter = from_below,
                 .leave = to_above,
                 .enter_back = from_above,
                 .leave_back = to_below,
                 .on_back_at_home = &at_home},
                crui::is<screen::map>(map_ui, {.on_left = &map_left}), crui::is<screen::timer>(timer_ui),
                crui::is<screen::message, screen::about>(message_ui, {.on_left = &message_left}),
                crui::is<screen::torch>(torch_page), crui::is<screen::home>(home_ui)));

// The same without transitions and with nothing to do at home, from another edge.
template <crui::detail::fixed Edge>
constexpr auto window_from = crui::group(
    {.size = {width * px, height * px}},
    crui::shown(nav, {.back = crui::swipe_from(Edge.s, depth * px)}, crui::is<screen::map>(map_ui),
                crui::is<screen::timer>(timer_ui), crui::is<screen::home>(home_ui), crui::otherwise(about_ui)));

// The same with a screen that is left another way: on the map the gesture does nothing.
constexpr auto window_with_a_stop = crui::group(
    {.size = {width * px, height * px}},
    crui::shown(nav, {.back = crui::swipe_from("bottom", depth * px), .enter = from_below, .leave = to_above},
                crui::is<screen::map>(map_ui, {.no_back_swipe = true}), crui::is<screen::timer>(timer_ui),
                crui::is<screen::home>(home_ui), crui::otherwise(about_ui)));

constinit crui::frame<width, height> frame;

// The panel counts the pieces LVGL draws.
int drawn = 0;
constexpr auto panel = [](crui::area) { ++drawn; };

void run(crui::application& app, int steps) {
  for (int i = 0; i < steps; ++i) app.advance(step_ms * ms), app.step();
}

// A finger down at `from`, moved six times by `dx` and `dy`, and lifted.
void drag(crui::application& app, crui::pointer<>& finger, crui::point from, int dx, int dy) {
  finger.press(from);
  run(app, 4);
  for (int i = 1; i <= 6; ++i) {
    finger.move({from.x + dx * i, from.y + dy * i});
    run(app, 4);
  }
  finger.release();
  run(app, 4);
}
void tap(crui::application& app, crui::pointer<>& finger, crui::point at) { drag(app, finger, at, 0, 0); }

constexpr int fast = 20;  // pixels a read: past LVGL's limit of a swipe
constexpr crui::point at_the_bottom{width / 2, height - depth / 2};
constexpr crui::point in_the_corner{width - 4, height - 4};
constexpr crui::point above_the_strip{width / 2, height - depth - 4};

// The text of the page that stands: the one page in sight, under the strip.
std::string_view page_in(lv_obj_t* holder) {
  std::string_view text;
  int pages = 0;
  for (std::int32_t i = 0; i < static_cast<std::int32_t>(lv_obj_get_child_count(holder)); ++i) {
    lv_obj_t* child = lv_obj_get_child(holder, i);
    if (lv_obj_get_child_count(child) == 0 || lv_obj_is_hidden(child)) continue;
    ++pages;
    text = lv_label_get_text(lv_obj_get_child(child, 0));
  }
  check(pages == 1);
  return text;
}

void the_page_of_the_screen_is_shown(crui::application& app, crui::obj on) {
  nav.home();
  auto w = crui::mount<window>(on);
  check(static_cast<bool>(w));
  check(page_in(w.root().raw()) == "home");
  nav.go(screen::map);
  run(app, steps_past_a_slide);
  check(page_in(w.root().raw()) == "map");
  nav.go(screen::timer);
  nav.go(screen::torch);
  run(app, steps_past_a_slide);
  check(page_in(w.root().raw()) == "torch");
  nav.back();
  run(app, steps_past_a_slide);
  check(page_in(w.root().raw()) == "timer");
  nav.home();
  run(app, steps_past_a_slide);
  check(page_in(w.root().raw()) == "home");
}

// The page of the screen that stood when the tree was mounted.
void a_tree_mounts_on_any_screen(crui::application& app, crui::obj on) {
  nav.home();
  nav.go(screen::torch);
  left.clear();
  auto w = crui::mount<window>(on);
  check(page_in(w.root().raw()) == "torch");
  nav.back();
  run(app, steps_past_a_slide);
  check(left == "t");
}

void a_screen_that_leaves_cleans_up(crui::obj on) {
  nav.home();
  auto w = crui::mount<window>(on);
  left.clear();
  nav.go(screen::torch);
  crui::settle();
  nav.go(screen::map);
  crui::settle();
  check(left.empty());  // the torch lies under the map
  nav.close(screen::torch);
  check(left.empty());  // before the next frame
  crui::settle();
  check(left == "t");
  nav.replace(screen::timer);
  crui::settle();
  check(left == "tm");
  nav.back();
  crui::settle();
  check(left == "tm");  // the timer has nothing to clean up
  // One arm of two screens is left with the last of them.
  left.clear();
  nav.go(screen::message);
  nav.go(screen::about);
  crui::settle();
  nav.back();
  crui::settle();
  check(left.empty());
  nav.back();
  crui::settle();
  check(left == "x");
  // Between two frames: a screen that came and went has left, one that went and came back has not.
  left.clear();
  nav.go(screen::map);
  nav.back();
  crui::settle();
  check(left == "m");
  nav.go(screen::map);
  crui::settle();
  left.clear();
  nav.back();
  nav.go(screen::map);
  crui::settle();
  check(left.empty());
  nav.home();
  crui::settle();
  check(left == "m");
  crui::settle();
  check(left == "m");  // once
}

// A follower that sends a screen away at once: it stood in the history, so it cleans up.
void a_screen_sent_away_at_once_cleans_up(crui::obj on) {
  nav.home();
  auto w = crui::mount<window>(on);
  crui::effect no_map{[](screen s) {
                        if (s == screen::map) nav.back();
                      },
                      nav};
  no_map.start();
  crui::settle();
  left.clear();
  nav.go(screen::map);
  crui::settle();
  check(left == "m" && nav.current() == screen::home);
}

// A tree that outlives its navigator takes itself off nothing.
constinit crui::navigator short_lived{screen::home};
constexpr auto orphan = crui::group(crui::shown(short_lived, {.back = crui::swipe_from("bottom", depth * px)},
                                                crui::is<screen::home>(home_ui), crui::otherwise(about_ui)));
void a_navigator_ends_before_its_tree(crui::obj on) {
  auto w = crui::mount<orphan>(on);
  std::destroy_at(&short_lived);
  std::ranges::fill(std::as_writable_bytes(std::span{&short_lived, 1}), std::byte{0xa5});
  w.unmount();
  std::construct_at(&short_lived, screen::home);
}

// .on_left that navigates: every screen that leaves because of it cleans up too, also one of an earlier arm.
constexpr auto restless = crui::group(
    {.size = {width * px, height * px}},
    crui::shown(nav, {.back = crui::swipe_from("bottom", depth * px)}, crui::is<screen::map>(map_ui, {.on_left = &map_left}),
                crui::is<screen::message>(message_ui, {.on_left = [] {
                                                         message_left();
                                                         nav.close(screen::map);
                                                         nav.go(screen::torch);
                                                       }}),
                crui::is<screen::torch>(torch_ui, {.on_left = &torch_left}), crui::is<screen::home>(home_ui),
                crui::otherwise(about_ui)));
void on_left_may_navigate(crui::obj on) {
  nav.home();
  auto w = crui::mount<restless>(on);
  left.clear();
  nav.go(screen::map);
  nav.go(screen::message);
  crui::settle();
  nav.back();
  crui::settle();
  check(left == "xm");
  check(nav.current() == screen::torch && page_in(w.root().raw()) == "torch");
  nav.back();
  crui::settle();
  check(left == "xmt" && nav.current() == screen::home);
}

// A screen whose arm shows nothing leaves with nothing to run.
constexpr auto bare = crui::group(
    {.size = {width * px, height * px}},
    crui::shown(nav, {.back = crui::swipe_from("bottom", depth * px)}, crui::is<screen::map>(), crui::is<screen::home>(home_ui),
                crui::otherwise(about_ui)));
void a_screen_that_shows_nothing_leaves(crui::obj on) {
  nav.home();
  auto w = crui::mount<bare>(on);
  nav.go(screen::map);
  crui::settle();
  nav.back();
  crui::settle();
  check(page_in(w.root().raw()) == "home");
}

// The strip is made after the first page: a heap that the page leaves full makes the mount say so.
std::optional<full_heap> no_room;
void fill_the_heap(crui::held<home_ui>) { no_room.emplace(0); }
constexpr auto fills_the_heap = crui::group(
    crui::shown(nav, {.back = crui::swipe_from("bottom", depth * px)}, crui::is<screen::home>(home_ui, {.on_shown = &fill_the_heap}),
                crui::otherwise()));
void no_room_for_the_strip(crui::obj on) {
  lv_log_register_print_cb([](lv_log_level_t, const char*) {});
  nav.home();
  crui::mounted<fills_the_heap> w;
  const auto r = w.mount(on);
  no_room.reset();
  check(!r && r.error() == crui::mount_error::out_of_memory);
  lv_log_register_print_cb(nullptr);
}

// ---- the gesture --------------------------------------------------------------------------

void the_gesture_goes_back_from_every_page(crui::application& app, crui::pointer<>& finger, crui::obj on) {
  nav.home();
  auto w = crui::mount<window>(on);
  run(app, 2);
  home_swipes = clicks = at_home_calls = 0;
  nav.go(screen::map);
  nav.go(screen::timer);
  run(app, steps_past_a_slide);
  drag(app, finger, at_the_bottom, 0, -fast);  // the timer's page scrolls, but not from the strip
  run(app, steps_past_a_slide);
  check(nav.current() == screen::map && page_in(w.root().raw()) == "map");
  drag(app, finger, in_the_corner, 0, -fast);  // the strip is as wide as the page
  run(app, steps_past_a_slide);
  check(nav.current() == screen::home);
  check(at_home_calls == 0);
  drag(app, finger, at_the_bottom, 0, -fast);  // nothing is before the home screen: the program's
  check(at_home_calls == 1 && nav.current() == screen::home);
  check(home_swipes == 0 && clicks == 0);  // no page saw any of it
}

// A screen with .no_back_swipe stays under the gesture, at rest and while it still comes in. The strip takes
// the press as on every screen, the screens after it go back as before, and so does nav.back().
void a_screen_may_stay_under_the_gesture(crui::application& app, crui::pointer<>& finger, crui::obj on) {
  nav.home();
  auto w = crui::mount<window_with_a_stop>(on);
  run(app, 2);
  nav.go(screen::map);
  drag(app, finger, at_the_bottom, 0, -fast);  // the map still slides in
  run(app, steps_past_a_slide);
  check(nav.current() == screen::map && page_in(w.root().raw()) == "map");
  home_swipes = clicks = 0;
  drag(app, finger, at_the_bottom, 0, -fast);
  tap(app, finger, at_the_bottom);
  run(app, steps_past_a_slide);
  check(nav.current() == screen::map && page_in(w.root().raw()) == "map");
  check(home_swipes == 0 && clicks == 0);  // the page saw none of it
  nav.go(screen::timer);
  run(app, steps_past_a_slide);
  drag(app, finger, at_the_bottom, 0, -fast);
  run(app, steps_past_a_slide);
  check(nav.current() == screen::map);
  nav.go(screen::about);  // a screen of crui::otherwise, which says nothing: it goes back
  run(app, steps_past_a_slide);
  drag(app, finger, at_the_bottom, 0, -fast);
  run(app, steps_past_a_slide);
  check(nav.current() == screen::map);
  nav.back();
  run(app, steps_past_a_slide);
  check(nav.current() == screen::home && page_in(w.root().raw()) == "home");
}

void only_the_gesture_goes_back(crui::application& app, crui::pointer<>& finger, crui::obj on) {
  nav.home();
  auto w = crui::mount<window>(on);
  nav.go(screen::map);
  run(app, steps_past_a_slide);
  home_swipes = clicks = 0;
  drag(app, finger, at_the_bottom, fast, 0);  // along the edge
  tap(app, finger, at_the_bottom);
  check(nav.current() == screen::map && home_swipes == 0 && clicks == 0);  // the strip keeps both from the page
  tap(app, finger, above_the_strip);
  check(clicks == 1);  // and nothing above it
  drag(app, finger, above_the_strip, 0, -fast);
  check(nav.current() == screen::map && home_swipes == 1);  // the page's own swipe
}

// The widget that holds the pages has a layout and lies in one that scrolls: the strip keeps its place along
// the pages, inside the padding, and a drag from it scrolls nothing. Nobody sees it, whatever the display's
// theme gives a widget.
constexpr auto framed = crui::group(
    {.scroll_dir = "ver", .size = {width * px, height * px}},
    crui::column({.size = {width * px, height * px}}, crui::shown(nav, {.back = crui::swipe_from("bottom", depth * px)},
                                                                  crui::is<screen::map>(map_ui), crui::is<screen::home>(home_ui),
                                                                  crui::otherwise(about_ui))),
    crui::box({.size = {width * px, 2 * height * px}, .y = height * px}));
void the_strip_keeps_to_its_edge(crui::application& app, crui::pointer<>& finger, crui::obj on) {
  nav.home();
  auto w = crui::mount<framed>(on);
  nav.go(screen::map);
  run(app, 2);
  lv_obj_t* strip = lv_obj_get_child(lv_obj_get_child(w.root().raw(), 0), -1);
  check(lv_obj_get_style_bg_opa(strip, LV_PART_MAIN) == LV_OPA_TRANSP && lv_obj_get_style_border_width(strip, LV_PART_MAIN) == 0);
  lv_area_t at, pages;
  lv_obj_get_coords(strip, &at);
  lv_obj_get_content_coords(lv_obj_get_parent(strip), &pages);
  check(at.x1 == pages.x1 && at.x2 == pages.x2 && at.y2 == pages.y2 && at.y1 == pages.y2 - depth + 1);
  drag(app, finger, {width / 2, at.y1 + depth / 2}, 0, -fast);
  check(nav.current() == screen::home);
  check(lv_obj_get_scroll_y(w.root().raw()) == 0);
}

// While a page slides the strip stands where it is, over both pages.
void a_swipe_back_during_a_slide_is_taken(crui::application& app, crui::pointer<>& finger, crui::obj on) {
  nav.home();
  auto w = crui::mount<window>(on);
  run(app, 2);
  nav.go(screen::map);
  run(app, 2);
  drag(app, finger, at_the_bottom, 0, -fast);
  check(nav.current() == screen::home);
  run(app, steps_past_a_slide);
  check(page_in(w.root().raw()) == "home");
}

// Without .on_back_at_home the home page gets what starts at the edge.
template <crui::detail::fixed Edge>
void an_edge_goes_back(crui::application& app, crui::pointer<>& finger, crui::obj on, crui::point from, int dx, int dy) {
  nav.home();
  auto w = crui::mount<window_from<Edge>>(on);
  run(app, 2);
  home_swipes = clicks = 0;
  tap(app, finger, from);
  drag(app, finger, from, dx, dy);
  check(clicks == 1 && home_swipes == 1);
  nav.go(screen::map);
  run(app, 2);
  tap(app, finger, from);
  drag(app, finger, from, dy, dx);  // along the edge
  check(nav.current() == screen::map);
  drag(app, finger, from, dx, dy);
  check(nav.current() == screen::home);
  check(clicks == 1 && home_swipes == 1);
  run(app, 2);
  tap(app, finger, from);
  check(clicks == 2);  // the home page has its edge again
}

// The strip is out of the way from the next frame on: a swipe that arrives before it, on the home screen
// with nothing to call, does nothing.
void a_swipe_at_home_before_the_next_frame_does_nothing(crui::application& app, crui::pointer<>& finger, crui::obj on) {
  nav.home();
  auto w = crui::mount<window_from<"bottom">>(on);
  nav.go(screen::map);
  run(app, 2);
  finger.press(at_the_bottom);
  run(app, 4);
  nav.home();
  finger.move({at_the_bottom.x, at_the_bottom.y - 4 * fast});
  app.step();
  check(nav.current() == screen::home);
  finger.release();
  run(app, steps_past_a_slide);
  check(page_in(w.root().raw()) == "home");
}

// ---- at random ------------------------------------------------------------------------------

// What the history must be: the screens from the home screen up.
struct model {
  std::vector<screen> screens{screen::home};

  void go(screen s) {
    const auto at = std::ranges::find(screens, s);
    if (at != screens.end())
      screens.erase(at + 1, screens.end());
    else
      screens.push_back(s);
  }
  void back() {
    if (screens.size() > 1) screens.pop_back();
  }
  void replace(screen s) {
    if (!std::ranges::contains(screens, s)) back();
    go(s);
  }
  void close(screen s) { std::erase(screens, s); }

  // The letters of the arms that clean up: the ones in the history now, and the ones since the last look.
  std::string standing() const {
    std::string letters;
    if (std::ranges::contains(screens, screen::map)) letters += 'm';
    if (std::ranges::contains(screens, screen::message) || std::ranges::contains(screens, screen::about)) letters += 'x';
    if (std::ranges::contains(screens, screen::torch)) letters += 't';
    return letters;
  }
  std::string stood;
  void note() {
    for (const char c : standing())
      if (!stood.contains(c)) stood += c;
  }
  // The arms left since the last look, in the order of the alphabet.
  std::string gone() {
    std::string letters;
    for (const char c : stood)
      if (!standing().contains(c)) letters += c;
    stood = standing();
    std::ranges::sort(letters);
    return letters;
  }
};

void steps_at_random_end_with_one_page(crui::application& app, crui::obj on) {
  constexpr screen all[] = {screen::map, screen::timer, screen::message, screen::torch, screen::about, screen::home};
  nav.home();
  auto w = crui::mount<window>(on);
  run(app, 2);
  left.clear();
  model expected;
  unsigned seed = 20261223;
  const auto next = [&seed](unsigned bound) {
    seed = seed * 1103515245u + 12345u;
    return (seed >> 16) % bound;
  };
  for (int round = 0; round < 300; ++round) {
    for (int change = 0; change < 6; ++change) {
      const screen s = all[next(6)];
      switch (next(6)) {
        case 0: nav.back(), expected.back(); break;
        case 1: nav.replace(s), expected.replace(s); break;
        case 2:
          if (s != screen::home) nav.close(s), expected.close(s);
          break;
        case 3:
          if (next(4) == 0) nav.home(), expected.go(screen::home);
          break;
        default: nav.go(s), expected.go(s); break;
      }
      check(nav.current() == expected.screens.back());
      expected.note();
      if (next(3) == 0) continue;  // two changes before one frame
      crui::settle();
      std::ranges::sort(left);
      check(left == expected.gone());
      left.clear();
      run(app, static_cast<int>(next(slide_ms / step_ms)));
    }
    run(app, steps_past_a_slide);
    std::ranges::sort(left);
    check(left == expected.gone());
    left.clear();
    constexpr std::string_view texts[] = {"map", "timer", "message", "torch", "message", "home"};
    check(page_in(w.root().raw()) == texts[static_cast<std::size_t>(expected.screens.back())]);
    lv_obj_t* strip = lv_obj_get_child(w.root().raw(), -1);
    check(lv_obj_get_child_count(strip) == 0 && !lv_obj_is_hidden(strip) && lv_obj_get_height(strip) == depth);
    const int before = drawn;
    lv_obj_invalidate(on.raw());
    run(app, 4);
    check(drawn > before);  // the display draws
    if (failures != 0) return;
  }
  // The way back from wherever it ended is the model's.
  while (expected.screens.size() > 1) {
    nav.back(), expected.back();
    check(nav.current() == expected.screens.back());
  }
}

// ---- contracts --------------------------------------------------------------------------------

constinit crui::state<screen> plain{screen::torch};
constexpr auto state_window = crui::group({.size = {width * px, height * px}},
                                          crui::shown(plain, crui::is<screen::torch>(torch_page), crui::otherwise(home_ui)));

void violate(std::string_view which, crui::obj on) {
  const auto no_screen = static_cast<screen>(99);
  if (which == "close_home") nav.close(screen::home);
  if (which == "close_no_screen") nav.close(no_screen);
  if (which == "go_no_screen") nav.go(no_screen);
  if (which == "replace_no_screen") nav.replace(no_screen);
  if (which == "home_no_screen") crui::navigator{no_screen}.home();
  if (which == "state_page_on_left") static_cast<void>(crui::mount<state_window>(on));
}

}  // namespace

int main(int argc, char** argv) {
  crui::application app;
  static auto to_the_panel = panel;
  crui::display display{app, frame, to_the_panel};
  crui::pointer finger{display};
  const crui::obj on = display.screen();
  if (argc == 2) {
    violate(argv[1], on);
    return 0;
  }
  a_screen_opens_over_the_one_that_stands();
  a_screen_that_is_there_is_gone_back_to();
  home_leaves_every_other_screen();
  a_screen_takes_the_place_of_another();
  a_screen_closes_wherever_it_stands();
  every_screen_finds_room();
  a_follower_reads_the_screen(on);
  a_watcher_may_navigate();
  a_navigator_ends_before_its_followers();
  the_page_of_the_screen_is_shown(app, on);
  a_tree_mounts_on_any_screen(app, on);
  a_screen_that_leaves_cleans_up(on);
  a_screen_sent_away_at_once_cleans_up(on);
  a_navigator_ends_before_its_tree(on);
  on_left_may_navigate(on);
  a_screen_that_shows_nothing_leaves(on);
  no_room_for_the_strip(on);
  the_gesture_goes_back_from_every_page(app, finger, on);
  only_the_gesture_goes_back(app, finger, on);
  a_screen_may_stay_under_the_gesture(app, finger, on);
  the_strip_keeps_to_its_edge(app, finger, on);
  a_swipe_back_during_a_slide_is_taken(app, finger, on);
  a_swipe_at_home_before_the_next_frame_does_nothing(app, finger, on);
  an_edge_goes_back<"bottom">(app, finger, on, at_the_bottom, 0, -fast);
  an_edge_goes_back<"top">(app, finger, on, {width / 2, depth / 2}, 0, fast);
  an_edge_goes_back<"left">(app, finger, on, {depth / 2, height / 2}, fast, 0);
  an_edge_goes_back<"right">(app, finger, on, {width - depth / 2, height / 2}, -fast, 0);
  steps_at_random_end_with_one_page(app, on);
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
