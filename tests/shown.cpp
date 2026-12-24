// crui::shown: a node that follows a state of an enum or a bool and shows the tree of its value,
// in the storage of the tree that holds it; and crui::when for a bool.
#include <crui/crui.hpp>
#include <crui/one_of.hpp>
#include <crui/repeat.hpp>
#include <crui/shown.hpp>

#include "check.hpp"
#include "full_heap.hpp"
#include "page_memory_use.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string_view>

namespace {

using namespace crui::units;

enum class page { home, settings, ink, none };

constinit crui::state<page> current{page::home};
constinit crui::state<bool> online{false};

// The pages: each a constexpr tree of its own, with its own ids.
constexpr auto home_ui = crui::column({.size = {200 * px, 100 * px}})[
    crui::label({.id = "title", .text = "Home"}), crui::button({.id = "go", .ext_click_area = 9, .size = {60 * px, 30 * px}})];
constexpr auto settings_ui = crui::column({.size = {200 * px, 100 * px}})[
    crui::label({.id = "title", .text = "Settings"}), crui::slider({.id = "level", .ext_click_area = 18}), crui::button({.id = "back", .ext_click_area = 24})];
constexpr auto online_ui = crui::label({.id = "status", .text = "online"});

// How many times each .on_shown ran, and the title it read through its handle.
int home_shown = 0;
std::string_view last_title;
crui::held<home_ui> kept_home;

// A task of the home page: it waits for a click on "go", switches the page, and looks at its own
// page right after. The switch waits for the refresh, so the page is still there.
bool task_saw_its_page = false;
bool task_ran = false;
crui::task<> switch_on_click(crui::held<home_ui> page) {
  co_await page->get<"go">().next().clicked;
  current = page::settings;
  task_ran = true;
  task_saw_its_page = page.has_value() && lv_obj_is_valid(page->get<"title">().raw());
}

void start_home(crui::held<home_ui> page) {
  crui::spawn(switch_on_click(page), page->root());
  ++home_shown;
  last_title = lv_label_get_text(page->get<"title">().raw());
  kept_home = page;
}

// Two large pages, for the peak of a switch.
constexpr int many[80] = {};
constexpr auto big_a = crui::column({.size = {200 * px, 100 * px}})[crui::for_each<many>([]<int I> { return crui::label({.text = "a"}); })];
constexpr auto big_b = crui::column({.size = {200 * px, 100 * px}, .style = crui::touch_unchecked<"a test of the memory">})[crui::for_each<many>([]<int I> { return crui::button(); })];
enum class big { a, b };
constinit crui::state<big> current_big{big::a};
constexpr auto big_window = crui::group({.size = {240 * px, 160 * px}})[
    crui::shown(current_big)[crui::is<big::a>(big_a), crui::is<big::b>(big_b)]];

// What the holder holds when an arm is shown: the old tree must be gone by then.
std::uint32_t children_when_shown = 0;
crui::held<settings_ui> kept_settings;
bool keep_settings = false;  // only while a test asks: a handle must not outlive its tree
void count_children(crui::held<settings_ui> page) {
  children_when_shown = lv_obj_get_child_count(lv_obj_get_parent(page->root().raw()));
  if (keep_settings) kept_settings = page;
}

constexpr auto window = crui::group({.id = "window", .size = {240 * px, 160 * px}})[
    crui::shown(current)[
        crui::is<page::home>(home_ui, {.on_shown = &start_home}),
        crui::is<page::settings, page::ink>(settings_ui, {.on_shown = &count_children}),
        crui::is<page::none>()]];

constexpr auto banner = crui::group({.size = {240 * px, 40 * px}})[crui::when(online)[online_ui]];

// A shown node in a tree inside a shown node's arm.
enum class tab { a, b };
constinit crui::state<tab> current_tab{tab::a};
constexpr auto tab_a = crui::label({.text = "a"});
constexpr auto tab_b = crui::label({.text = "b"});
constexpr auto tabs = crui::group({.size = {100 * px, 40 * px}})[crui::shown(current_tab)[crui::is<tab::a>(tab_a), crui::is<tab::b>(tab_b)]];
enum class outer_page { first, second };
constinit crui::state<outer_page> outer{outer_page::first};
constexpr auto nested = crui::group({.size = {240 * px, 100 * px}})[
    crui::shown(outer)[crui::is<outer_page::first>(tabs), crui::otherwise()]];

std::size_t heap_used() {
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  return m.total_size - m.free_size;
}

// The widget that holds the shown tree, and the text of the first label of what it shows.
lv_obj_t* holder_of(const crui::mounted<window>& w) { return w.get<"window">().raw(); }

const char* shown_title(const crui::mounted<window>& w) {
  lv_obj_t* h = holder_of(w);
  if (lv_obj_get_child_count(h) == 0) return "";
  return lv_label_get_text(lv_obj_get_child(lv_obj_get_child(h, 0), 0));
}

void shows_the_arm_of_the_value(crui::obj screen) {
  current = page::home;
  home_shown = 0;
  auto w = crui::mount<window>(screen);
  check(w.has_value());
  check(std::string_view{shown_title(w)} == "Home");
  check(home_shown == 1 && last_title == "Home" && kept_home.has_value());

  current = page::settings;
  check(std::string_view{shown_title(w)} == "Home");  // the switch waits for the refresh
  check(kept_home.has_value());
  crui::settle();
  check(std::string_view{shown_title(w)} == "Settings");
  check(!kept_home.has_value());  // the handle sees that home is gone

  // Two values of one arm keep the tree.
  lv_obj_t* settings_root = lv_obj_get_child(holder_of(w), 0);
  current = page::ink;
  crui::settle();
  check(lv_obj_get_child(holder_of(w), 0) == settings_root);

  // An arm without a tree shows nothing.
  current = page::none;
  crui::settle();
  check(lv_obj_get_child_count(holder_of(w)) == 0);

  current = page::home;
  crui::settle();
  check(std::string_view{shown_title(w)} == "Home" && home_shown == 2 && kept_home.has_value());
  kept_home = {};  // a handle must not outlive its tree
}

void several_changes_build_once(crui::obj screen) {
  current = page::home;
  home_shown = 0;
  auto w = crui::mount<window>(screen);
  current = page::settings;
  current = page::none;
  current = page::home;
  crui::settle();
  check(home_shown == 1);  // back where it was: nothing was rebuilt
  current = page::settings;
  current = page::none;
  crui::settle();
  check(lv_obj_get_child_count(holder_of(w)) == 0);
  kept_home = {};  // a handle must not outlive its tree
}

void the_refresh_switches(crui::obj screen) {
  current = page::home;
  auto w = crui::mount<window>(screen);
  current = page::settings;
  lv_refr_now(nullptr);
  check(std::string_view{shown_title(w)} == "Settings");
  kept_home = {};  // a handle must not outlive its tree
}

void when_shows_while_true(crui::obj screen) {
  online = false;
  auto b = crui::mount<banner>(screen);
  check(b.has_value() && lv_obj_get_child_count(b.root().raw()) == 0);
  online = true;
  crui::settle();
  check(lv_obj_get_child_count(b.root().raw()) == 1);
  online = false;
  crui::settle();
  check(lv_obj_get_child_count(b.root().raw()) == 0);
}

void nests(crui::obj screen) {
  outer = outer_page::first;
  current_tab = tab::a;
  auto n = crui::mount<nested>(screen);
  check(n.has_value());
  lv_obj_t* tabs_root = lv_obj_get_child(n.root().raw(), 0);
  check(std::string_view{lv_label_get_text(lv_obj_get_child(tabs_root, 0))} == "a");
  current_tab = tab::b;
  crui::settle();
  check(std::string_view{lv_label_get_text(lv_obj_get_child(tabs_root, 0))} == "b");
  outer = outer_page::second;
  current_tab = tab::a;  // the inner node is gone with its arm: nothing follows it now
  crui::settle();
  check(lv_obj_get_child_count(n.root().raw()) == 0);
  outer = outer_page::first;
  crui::settle();
  check(lv_obj_get_child_count(n.root().raw()) == 1);
}

// The old tree goes before the new one is built: the peak of a switch is the larger tree, not
// both. Measured as the heap after each switch, which must come back to the same number.
void switches_without_growth(crui::obj screen) {
  current = page::home;
  auto w = crui::mount<window>(screen);
  for (int i = 0; i < 100; ++i) {
    current = page::settings;
    crui::settle();
    current = page::home;
    crui::settle();
  }
  const std::size_t after_100 = heap_used();
  for (int i = 0; i < 2000; ++i) {
    current = page::settings;
    crui::settle();
    current = page::home;
    crui::settle();
  }
  check(heap_used() == after_100);
}

std::size_t heap_peak() {
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  return m.max_used;
  kept_home = {};  // a handle must not outlive its tree
}

// The old tree is deleted before the new one is built, so a switch between two large pages
// never holds both: the heap's peak stays below the two together.
void deletes_before_it_builds(crui::obj screen) {
  current = page::home;
  {
    auto w = crui::mount<window>(screen);
    current = page::settings;
    crui::settle();
    check(children_when_shown == 1);
  }
  current_big = big::b;
  std::size_t with_b = 0;
  {
    auto w = crui::mount<big_window>(screen);
    with_b = heap_used();
  }
  current_big = big::a;
  const std::size_t base = heap_used();
  auto w = crui::mount<big_window>(screen);
  const std::size_t with_a = heap_used();
  const std::size_t peak_before = heap_peak();
  current_big = big::b;
  crui::settle();
  const std::size_t one_page = std::max(with_a, with_b) - base;
  const std::size_t both_pages = (with_a - base) + (with_b - base);
  const std::size_t peak = std::max(heap_peak(), peak_before) - base;
  if constexpr (crui::detail::built_with<>.page_memory) {
    // Each page is in the block of its slot: nothing of either page spilled into the shared pool.
    const page_memory_use use = page_memory_now();
    check(use.used > 0 && use.spilled == 0 && use.outside == 0);
  } else {
    check(heap_peak() <= std::max(peak_before, base + one_page + one_page / 4));
    check(peak < both_pages);
  }

  kept_home = {};  // a handle must not outlive its tree
}

// A real click on a button of the home page, whose task switches to settings.
void a_click_switches(crui::obj screen) {
  lv_test_indev_create_all();
  current = page::home;
  auto w = crui::mount<window>(screen);
  lv_refr_now(nullptr);
  lv_area_t at;
  lv_obj_get_coords(lv_obj_get_child(lv_obj_get_child(holder_of(w), 0), 1), &at);
  lv_test_mouse_click_at((at.x1 + at.x2) / 2, (at.y1 + at.y2) / 2);
  check(task_ran && task_saw_its_page);
  lv_refr_now(nullptr);
  check(std::string_view{shown_title(w)} == "Settings");
  kept_home = {};  // a handle must not outlive its tree
}

// A tree with crui::shown in a crui::one_of slot.
constexpr auto other = crui::label({.text = "other"});
constinit crui::one_of<window, other> slot;

void in_a_one_of(crui::obj screen) {
  current = page::home;
  check(slot.mount<window>(screen).has_value());
  current = page::settings;
  crui::settle();
  check(slot.visit([](crui::held<window> w) { return std::string_view{shown_title(*w)}; },
                   [](crui::held<other>) { return std::string_view{}; }) == std::optional<std::string_view>{"Settings"});
  check(slot.mount<other>(screen).has_value());
  current = page::home;
  crui::settle();
  slot.unmount();
}

void ends_with_its_tree(crui::obj screen) {
  current = page::home;
  {
    auto w = crui::mount<window>(screen);
    check(kept_home.has_value());
    current = page::settings;  // queued, then the tree goes before the refresh
    kept_home = {};            // a handle must not outlive its tree's crui::mounted
  }
  crui::settle();  // the queue no longer holds the ended node
  check(lv_obj_get_child_count(screen.raw()) == 0);
}

void the_root_deleted_from_outside(crui::obj screen) {
  current = page::home;
  auto w = crui::mount<window>(screen);
  lv_obj_delete(w.root().raw());
  check(!w.has_value() && !kept_home.has_value());
  current = page::settings;
  crui::settle();
  check(lv_obj_get_child_count(screen.raw()) == 0);
  kept_home = {};  // a handle must not outlive its tree
}

void focus_moves_to_the_new_page(crui::obj screen) {
  lv_group_t* g = lv_group_create();
  lv_group_set_default(g);
  current = page::home;
  auto w = crui::mount<window>(screen);
  lv_group_focus_obj(lv_obj_get_child(lv_obj_get_child(holder_of(w), 0), 1));  // home's button
  current = page::settings;
  crui::settle();
  lv_obj_t* settings_root = lv_obj_get_child(holder_of(w), 0);
  lv_obj_t* focused = lv_group_get_focused(g);
  check(focused != nullptr && lv_obj_get_parent(focused) == settings_root);
  check(focused == lv_obj_get_child(settings_root, 1));  // the slider: the first of the page in the group
  lv_group_set_default(nullptr);
  lv_group_delete(g);
}

// A handle to a page is empty once another tree is in its slot, whichever tree that is.
void a_handle_sees_another_tree_in_its_slot(crui::obj screen) {
  keep_settings = true;
  current = page::settings;
  auto w = crui::mount<window>(screen);
  check(w.has_value() && kept_settings.has_value());
  current = page::home;
  crui::settle();
  check(!kept_settings.has_value() && kept_home.has_value());
  current = page::settings;
  crui::settle();
  check(kept_settings.has_value() && !kept_home.has_value());
  w.unmount();
  kept_settings = {};
  kept_home = {};
  keep_settings = false;
}

// A page that LVGL's heap has no room for is not shown, and its .on_shown does not run; with room again,
// the next change shows its page.
enum class size_of_page { small, large };
constinit crui::state<size_of_page> current_size{size_of_page::small};
constexpr auto small_page = crui::label({.text = "s"});
int large_shown = 0;
void count_large(crui::held<big_b>) { ++large_shown; }
constexpr auto sized_window = crui::group({.size = {240 * px, 160 * px}})[
    crui::shown(current_size)[crui::is<size_of_page::small>(small_page), crui::is<size_of_page::large>(big_b, {.on_shown = &count_large})]];

// One slot, no transition: the new page replaces the old one in its block. A switch that LVGL starts from
// a display event ends a page whose labels have not been laid out yet, so LVGL still holds a piece of its
// block (the display's event for each label); the new page is built around that piece, in the same block.
enum class lone { first, second, third };
constinit crui::state<lone> current_lone{lone::first};
int lone_shown = 0;
constexpr int several[12] = {};
constexpr auto lone_first = crui::column()[crui::for_each<several>([]<int I> { return crui::label({.text = "first"}); })];
constexpr auto lone_second = crui::column()[crui::for_each<several>([]<int I> { return crui::label({.text = "second"}); })];
void second_follows(crui::held<lone_first>) {
  ++lone_shown;
  current_lone = lone::second;  // while the display's event is sent: the first page ends before its labels are laid out
}
constexpr auto lone_window = crui::group({.size = {240 * px, 160 * px}})[
    crui::shown(current_lone, {.alive = 1})[crui::is<lone::first>(lone_first, {.on_shown = &second_follows}),
                                             crui::is<lone::second, lone::third>(lone_second)]];

void a_page_replaces_one_that_lvgl_still_holds(crui::obj screen, lv_display_t* display) {
  current_lone = lone::first;
  lone_shown = 0;
  auto w = crui::mount<lone_window>(screen);
  lv_refr_now(display);
  lv_refr_now(display);
  check(lone_shown == 1 && lv_obj_get_child_count(lv_obj_get_child(w.root().raw(), 0)) == std::size(several));
  if constexpr (crui::detail::built_with<>.page_memory) {
    const page_memory_use use = page_memory_now();
    check(use.spilled == 0 && use.outside == 0);
  }
  w.unmount();
}

void a_page_without_room_is_not_shown(crui::obj screen) {
  lv_log_register_print_cb([](lv_log_level_t, const char*) {});
  current_size = size_of_page::small;
  auto w = crui::mount<sized_window>(screen);
  check(w.has_value());
  {
    full_heap full{0};
    current_size = size_of_page::large;
    crui::settle();
    check(lv_obj_get_child_count(w.root().raw()) == 0 && large_shown == 0);
  }
  current_size = size_of_page::small;
  crui::settle();
  current_size = size_of_page::large;
  crui::settle();
  check(lv_obj_get_child_count(w.root().raw()) == 1 && large_shown == 1);
  w.unmount();
  lv_log_register_print_cb(nullptr);
}

// A page that follows a state lets go of it when the tree that holds the node ends.
enum class one_page { only };
constinit crui::state<one_page> current_one{one_page::only};
constinit crui::state<const char*> caption{"a"};
constexpr auto captioned = crui::label({.text = crui::bind(caption)});
constexpr auto caption_window = crui::group({.size = {100 * px, 40 * px}})[crui::shown(current_one)[crui::is<one_page::only>(captioned)]];

void a_page_lets_go_of_its_state(crui::obj screen) {
  auto w = crui::mount<caption_window>(screen);
  check(w.has_value() && !crui::detail::graph_access::watchers(caption).empty());
  w.unmount();
  check(crui::detail::graph_access::watchers(caption).empty());
  caption = "b";  // nobody follows it
  // A shown node in a page follows its state from the storage of the page, which ends with it.
  outer = outer_page::first;
  auto n = crui::mount<nested>(screen);
  check(n.has_value() && !crui::detail::graph_access::watchers(current_tab).empty());
  n.unmount();
  check(crui::detail::graph_access::watchers(current_tab).empty());
}

// Pages whose root is the one widget of the group they have, its arms written in another order than the enum's.
enum class knob { first, second };
constinit crui::state<knob> current_knob{knob::first};
constexpr auto first_knob = crui::button({.size = {40 * px, 30 * px}});
constexpr auto second_knob = crui::button({.size = {50 * px, 30 * px}});
constexpr auto knobs = crui::group({.size = {100 * px, 40 * px}, .style = crui::touch_unchecked<"a test of the focus">})[
    crui::shown(current_knob)[crui::is<knob::second>(second_knob), crui::is<knob::first>(first_knob)]];  // not in the enum's order

// With a widget of the group outside the node, LVGL gives that widget the focus when the old page goes; the
// node moves it on to the first widget of the new page. A focus outside the node stays where it is.
void focus_moves_past_the_widgets_outside(crui::obj screen) {
  lv_group_t* g = lv_group_create();
  lv_group_set_default(g);
  lv_obj_t* outside = lv_button_create(screen.raw());  // first in the group
  current = page::home;
  current_knob = knob::first;
  auto w = crui::mount<window>(screen);
  auto k = crui::mount<knobs>(screen);
  check(w.has_value() && k.has_value());
  if (!w.has_value() || !k.has_value()) return;
  lv_group_focus_obj(lv_obj_get_child(lv_obj_get_child(holder_of(w), 0), 1));  // home's button
  current = page::settings;
  crui::settle();
  lv_obj_t* settings_root = lv_obj_get_child(holder_of(w), 0);
  check(lv_group_get_focused(g) == lv_obj_get_child(settings_root, 1));  // the slider

  lv_obj_t* knob_holder = k.root().raw();
  lv_group_focus_obj(lv_obj_get_child(knob_holder, 0));
  current_knob = knob::second;
  crui::settle();
  check(lv_group_get_focused(g) == lv_obj_get_child(knob_holder, 0));  // the new page's root itself

  lv_group_focus_obj(outside);
  current = page::home;
  current_knob = knob::first;
  crui::settle();
  check(lv_group_get_focused(g) == outside);

  w.unmount();
  k.unmount();
  lv_obj_delete(outside);
  lv_group_set_default(nullptr);
  lv_group_delete(g);
}

// A page that comes gives the focus to its first button that is not hidden, itself or by what it lies in.
enum class rest { first, second };
constinit crui::state<rest> resting{rest::first};
constexpr auto all_hidden = crui::group(crui::button({.hidden = true}), crui::button({.hidden = true}));
constexpr auto one_hidden = crui::group(crui::group({.hidden = true}, crui::button()), crui::button());
constexpr auto rests = crui::group(
  {.style = crui::touch_unchecked<"a test of the focus">},
  crui::shown(resting, crui::is<rest::first>(all_hidden), crui::is<rest::second>(one_hidden)));

void focus_passes_the_hidden_widgets(crui::obj screen) {
  lv_group_t* g = lv_group_create();
  lv_group_set_default(g);
  auto w = crui::mount<rests>(screen);
  check(w.has_value());
  lv_obj_t* holder = w.root().raw();
  resting          = rest::second;
  crui::settle();
  check(lv_group_get_focused(g) == lv_obj_get_child(lv_obj_get_child(holder, 0), 1));
  w.unmount();
  lv_group_set_default(nullptr);
  lv_group_delete(g);
}

// A page that comes is shown from its top, also when the focus goes to a button far below it.
enum class sheet { short_one, long_one };
constinit crui::state<sheet> sheets{sheet::short_one};
constexpr auto short_sheet = crui::group(crui::button());
constexpr auto long_sheet = crui::group(crui::button({.y = 500 * px}));
constexpr auto two_sheets = crui::group(
  {.style = crui::touch_unchecked<"a test of the focus">},
  crui::shown(sheets, crui::is<sheet::short_one>(short_sheet), crui::is<sheet::long_one>(long_sheet)));

void a_page_comes_from_its_top(crui::obj screen) {
  lv_group_t* g = lv_group_create();
  lv_group_set_default(g);
  lv_obj_t* outside = lv_button_create(screen.raw());  // alone in a group, a new button has the focus at once
  auto w = crui::mount<two_sheets>(screen);
  check(w.has_value());
  lv_group_focus_obj(lv_obj_get_child(lv_obj_get_child(w.root().raw(), 0), 0));
  sheets = sheet::long_one;
  crui::settle();
  lv_obj_t* root = lv_obj_get_child(w.root().raw(), 0);
  lv_obj_t* far_button = lv_obj_get_child(root, 0);
  const auto scrolled = [root] {  // LVGL scrolls to the focus with an animation
    lv_tick_inc(1000);
    lv_anim_refr_now();
    return lv_obj_get_scroll_y(root);
  };
  check(lv_group_get_focused(g) == far_button);
  check(scrolled() == 0);
  lv_obj_send_event(far_button, LV_EVENT_FOCUSED, nullptr);  // the bezel comes to it later: it scrolls as ever
  check(scrolled() > 0);
  w.unmount();
  lv_obj_delete(outside);
  lv_group_set_default(nullptr);
  lv_group_delete(g);
}

}  // namespace

int main() {
  lv_init();
  lv_display_t* display = lv_test_display_create(320, 240);
  lv_display_set_theme(display, nullptr);
  lv_display_add_event_cb(display, &crui::detail::drain_deferred, LV_EVENT_REFR_START, nullptr);
  auto screen = crui::screen_active();

  shows_the_arm_of_the_value(screen);
  several_changes_build_once(screen);
  the_refresh_switches(screen);
  when_shows_while_true(screen);
  nests(screen);
  switches_without_growth(screen);
  deletes_before_it_builds(screen);
  a_click_switches(screen);
  in_a_one_of(screen);
  ends_with_its_tree(screen);
  the_root_deleted_from_outside(screen);
  focus_moves_to_the_new_page(screen);
  focus_moves_past_the_widgets_outside(screen);
  focus_passes_the_hidden_widgets(screen);
  a_page_comes_from_its_top(screen);
  a_handle_sees_another_tree_in_its_slot(screen);
  a_page_replaces_one_that_lvgl_still_holds(screen, display);
  a_page_without_room_is_not_shown(screen);
  a_page_lets_go_of_its_state(screen);

  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
  kept_home = {};  // a handle must not outlive its tree
}
