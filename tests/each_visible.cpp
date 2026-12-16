// crui::each_visible: a window keeps the widgets of the rows it shows, and a row that comes in
// takes the widgets of one that left. Where the list stands follows a state.

#include <crui/list.hpp>
#include <crui/crui.hpp>

#include "check.hpp"
#include "full_heap.hpp"

#include <cstdlib>
#include <cstring>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace crui::units;

//! [window]
struct entry {
  crui::counter hour;
  const char* title;
};

constexpr int entries_room = 40;
constexpr int row_height = 40;
constexpr int kept_rows = 5;  // four rows fit the window, and its edges cut one more while it moves
constexpr std::size_t heap_step = 256;  // bytes left free, one step more in each try of a mount
constexpr std::size_t heap_steps = 24;

constinit crui::list<entry, entries_room> entries;
constinit crui::state pan{0 * px};  // how far the list has moved

constexpr auto entry_row = crui::group({.size = {100 * pct, row_height * px}},
                                       crui::label({.text = crui::bind(&entry::title)}));

constexpr auto agenda = crui::group(
    {.size = {320 * px, 160 * px}},
    crui::each_visible(entries, {.at = crui::bind(pan), .row_size = row_height * px, .rows = kept_rows},
                       entry_row));
//! [window]

constexpr const char* const names[] = {"zero", "one", "two",   "three", "four", "five",
                                       "six",  "seven", "eight", "nine",  "ten",  "eleven"};
constexpr int named = 12;

// The arithmetic of the window, where the compiler can check it.
static_assert(crui::detail::top_row(0, row_height) == 0);
static_assert(crui::detail::top_row(row_height - 1, row_height) == 0);
static_assert(crui::detail::top_row(row_height, row_height) == 1);
static_assert(crui::detail::top_row(-1, row_height) == -1);
static_assert(crui::detail::top_row(-row_height, row_height) == -1);
static_assert(crui::detail::top_row(-row_height - 1, row_height) == -2);
static_assert(crui::detail::row_in_slot(0, 3, kept_rows) == 3);
static_assert(crui::detail::row_in_slot(1, 0, kept_rows) == 5);
static_assert(crui::detail::row_in_slot(1, 1, kept_rows) == 1);
static_assert(crui::detail::row_in_slot(-2, 3, kept_rows) == -2);
static_assert(crui::detail::row_in_slot(-2, 4, kept_rows) == -1);
static_assert(crui::detail::row_in_slot(-2, 0, kept_rows) == 0);
static_assert(crui::detail::row_in_slot(7, 2, kept_rows) == 7);
static_assert(crui::detail::row_in_slot(7, 1, kept_rows) == 11);

std::size_t free_bytes() {
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  return m.free_size;
}

void fill(int rows) {
  entries.clear();
  for (int i = 0; i < rows; ++i) check(entries.push_back({i, names[i % named]}).has_value());
}

lv_obj_t* widget(crui::obj window, int slot) { return lv_obj_get_child(window.raw(), slot); }
bool hidden(lv_obj_t* w) { return lv_obj_is_hidden(w); }
const char* text(lv_obj_t* w) { return lv_label_get_text(lv_obj_get_child(w, 0)); }
int y_of(lv_obj_t* w) { return lv_obj_get_y_aligned(w); }
int children(crui::obj window) { return static_cast<int>(lv_obj_get_child_count(window.raw())); }

// Whether kept widget `slot` shows the row named `name`, `y` below the window's top.
bool shows(crui::obj window, int slot, const char* name, int y) {
  lv_obj_t* w = widget(window, slot);
  return !hidden(w) && std::strcmp(text(w), name) == 0 && y_of(w) == y;
}

int hidden_widgets(crui::obj window) {
  int n = 0;
  for (int i = 0; i < children(window); ++i) n += hidden(widget(window, i)) ? 1 : 0;
  return n;
}

void a_long_list_costs_the_kept_rows(crui::obj screen) {
  fill(entries_room);
  pan = 0 * px;
  auto root = crui::mount<agenda>(screen);
  if (!root) return check(false);
  const crui::obj window = root->root();
  check(children(window) == kept_rows);
  check(hidden_widgets(window) == 0);
  for (int i = 0; i < kept_rows; ++i) check(shows(window, i, names[i], i * row_height));
}

// A move by less than a row moves the widgets, and each keeps its row.
void a_small_move_moves_the_widgets(crui::obj screen) {
  fill(entries_room);
  pan = 0 * px;
  auto root = crui::mount<agenda>(screen);
  if (!root) return check(false);
  const crui::obj window = root->root();
  pan = 25 * px;
  for (int i = 0; i < kept_rows; ++i) check(shows(window, i, names[i], i * row_height - 25));
}

// A move by one row: the widgets of the row that left show the row that came in, and the
// other rows keep theirs.
void a_row_that_comes_in_takes_the_widgets_of_one_that_left(crui::obj screen) {
  fill(entries_room);
  pan = 0 * px;
  auto root = crui::mount<agenda>(screen);
  if (!root) return check(false);
  const crui::obj window = root->root();
  lv_obj_t* first = widget(window, 0);
  pan = row_height * px;
  check(widget(window, 0) == first && children(window) == kept_rows);
  check(shows(window, 0, "five", 4 * row_height));
  for (int i = 1; i < kept_rows; ++i) check(shows(window, i, names[i], (i - 1) * row_height));
  pan = 7 * row_height * px;  // a jump: every widget shows another row
  check(shows(window, 2, "seven", 0) && shows(window, 3, "eight", row_height));
  check(shows(window, 4, "nine", 2 * row_height) && shows(window, 0, "ten", 3 * row_height));
  check(shows(window, 1, "eleven", 4 * row_height));
  pan = 0 * px;  // and back
  for (int i = 0; i < kept_rows; ++i) check(shows(window, i, names[i], i * row_height));
}

// Before the first row and after the last there is nothing: the widgets left over are hidden.
void the_ends_of_the_list_are_empty(crui::obj screen) {
  fill(6);
  pan = -2 * row_height * px;
  auto root = crui::mount<agenda>(screen);
  if (!root) return check(false);
  const crui::obj window = root->root();
  check(hidden_widgets(window) == 2 && hidden(widget(window, 3)) && hidden(widget(window, 4)));
  check(shows(window, 0, "zero", 2 * row_height) && shows(window, 2, "two", 4 * row_height));
  pan = -15 * px;  // the row before the first is cut by the top: one widget has no row
  check(hidden_widgets(window) == 1 && hidden(widget(window, 4)));
  check(shows(window, 0, "zero", 15) && shows(window, 3, "three", 3 * row_height + 15));
  pan = 4 * row_height * px;  // rows 4 and 5 are the last
  check(hidden_widgets(window) == 3);
  check(shows(window, 4, "four", 0) && shows(window, 0, "five", row_height));
  pan = 100 * row_height * px;  // far past the end
  check(hidden_widgets(window) == kept_rows);
  pan = -100 * row_height * px;  // and far before the start
  check(hidden_widgets(window) == kept_rows);
  pan = 0 * px;
  check(hidden_widgets(window) == 0 && shows(window, 0, "zero", 0));
}

// A change of the list reaches the window: the rows it shows are set again.
void a_change_of_the_list_is_shown(crui::obj screen) {
  fill(3);
  pan = 0 * px;
  auto root = crui::mount<agenda>(screen);
  if (!root) return check(false);
  const crui::obj window = root->root();
  check(hidden_widgets(window) == 2);
  check(entries.push_back({3, "added"}).has_value());
  check(hidden_widgets(window) == 1 && shows(window, 3, "added", 3 * row_height));
  entries.update(1, [](entry& e) { e.title = "changed"; });
  check(shows(window, 1, "changed", row_height));
  check(entries.insert(0, {9, "in front"}).has_value());
  check(shows(window, 0, "in front", 0) && shows(window, 1, "zero", row_height));
  check(shows(window, 2, "changed", 2 * row_height) && hidden_widgets(window) == 0);
  entries.move(0, 2);
  check(shows(window, 0, "zero", 0) && shows(window, 2, "in front", 2 * row_height));
  entries.erase(0);  // the row is still in the list while the window hears of it
  check(shows(window, 0, "changed", 0) && shows(window, 1, "in front", row_height));
  check(shows(window, 2, "two", 2 * row_height) && shows(window, 3, "added", 3 * row_height));
  check(hidden_widgets(window) == 1 && children(window) == kept_rows);
  entries.erase(3);  // the last row
  check(hidden_widgets(window) == 2 && shows(window, 2, "two", 2 * row_height));
  entries.clear();
  check(hidden_widgets(window) == kept_rows);
}

// A label shows a text of its row where it lies, with no copy. A widget that shows no row any
// more shows the text of none: the row may end while LVGL still holds the widget.
void a_widget_with_no_row_lets_go_of_its_text(crui::obj screen) {
  fill(3);
  pan = 0 * px;
  auto root = crui::mount<agenda>(screen);
  if (!root) return check(false);
  const crui::obj window = root->root();
  check(std::strcmp(text(widget(window, 3)), "") == 0 && std::strcmp(text(widget(window, 4)), "") == 0);
  entries.erase(2);
  check(std::strcmp(text(widget(window, 2)), "") == 0 && std::strcmp(text(widget(window, 1)), "one") == 0);
  pan = 2 * row_height * px;  // rows 0 and 1 leave the window, and nothing comes in
  check(hidden_widgets(window) == kept_rows);
  entries.clear();
  for (int i = 0; i < kept_rows; ++i) check(std::strcmp(text(widget(window, i)), "") == 0);
}

// The rows stand where the state says, so the window is no scroll container of LVGL: a drag
// would move the kept rows apart from the state.
void the_window_does_not_scroll(crui::obj screen) {
  fill(entries_room);
  pan = 0 * px;
  auto root = crui::mount<agenda>(screen);
  if (!root) return check(false);
  check(!lv_obj_is_scrollable(root->root().raw()));
}

// A state that lets go of its watchers leaves the window where it stood, also for a change of
// the list afterwards.
void the_window_stays_when_its_state_lets_go(crui::obj screen) {
  fill(8);
  pan = row_height * px;
  auto root = crui::mount<agenda>(screen);
  if (!root) return check(false);
  const crui::obj window = root->root();
  pan.reset();
  pan = 5 * row_height * px;  // nobody follows it any more
  check(shows(window, 1, "one", 0));
  entries.update(1, [](entry& e) { e.title = "still here"; });
  check(entries.insert(0, {9, "in front"}).has_value());
  check(shows(window, 1, "zero", 0) && shows(window, 2, "still here", row_height));
  entries.erase(0);
  pan = 0 * px;
}

// A handler of a row may move the list or change it while the window sets that row's fields.
// The window then shows the place and the rows of the end, and no row twice or by halves.
enum class meddling { none, jumps, adds_in_front, erases, mounts_a_window, ends_the_window };
constinit meddling meddles = meddling::none;
constexpr int jump_to = 9 * row_height;

// A window whose rows have no handler: the same list at the same place.
constexpr auto quiet_row = crui::group(
    {.size = {100 * pct, row_height * px}},
    crui::textarea({.text = crui::bind(&entry::title)}),
    crui::label({.text = crui::bind(&entry::hour, "{}")}));

constexpr auto quiet = crui::group(
    {.size = {320 * px, 160 * px}},
    crui::each_visible(entries, {.at = crui::bind(pan), .row_size = row_height * px, .rows = kept_rows},
                       quiet_row));

constinit crui::mounted<quiet> late;        // what a handler mounts
constinit lv_obj_t* to_end = nullptr;  // what a handler deletes

// Writes over everything LVGL's heap has free. LVGL's own heap leaves a freed widget readable, so
// a pass that went on with a deleted widget would get away with it: after this it does not.
void write_over_what_is_free() {
  constexpr std::size_t largest = std::size_t{1} << 23;
  constexpr int filler = 0xFF;
  std::vector<void*> blocks;
  for (std::size_t size = largest; size >= sizeof(void*); size /= 2) {
    while (void* block = lv_malloc(size)) {
      std::memset(block, filler, size);
      blocks.push_back(block);
    }
  }
  for (void* block : blocks) lv_free(block);
}

void end_it() {
  lv_obj_delete(std::exchange(to_end, nullptr));
  write_over_what_is_free();
}

void meddle() {
  const meddling now = std::exchange(meddles, meddling::none);  // once
  if (now == meddling::jumps) pan = jump_to * px;
  if (now == meddling::mounts_a_window) check(late.mount(crui::screen_active()).has_value());
  if (now == meddling::ends_the_window) end_it();
  if (now == meddling::adds_in_front) check(entries.insert(0, {99, "in front"}).has_value());
  if (now == meddling::erases) entries.erase(0);
}

constexpr auto meddling_row = crui::group(
    {.size = {100 * pct, row_height * px}},
    crui::textarea({.text = crui::bind(&entry::title), .on_value_changed = &meddle}),
    crui::label({.text = crui::bind(&entry::hour, "{}")}));  // set after the text area: a second field

constexpr auto meddled = crui::group(
    {.size = {320 * px, 160 * px}},
    crui::each_visible(entries, {.at = crui::bind(pan), .row_size = row_height * px, .rows = kept_rows},
                       meddling_row));

// Whether every kept widget shows the row the list has for it now, where the state says.
bool agrees(crui::obj window) {
  const int at = pan.get().raw();
  const int top = static_cast<int>(crui::detail::top_row(at, row_height));
  bool all = true;
  for (int row = top; row < top + kept_rows; ++row) {
    lv_obj_t* w = widget(window, row % kept_rows);
    const bool there = row < static_cast<int>(entries.size());
    all = all && hidden(w) == !there;
    if (!there) continue;
    all = all && y_of(w) == row * row_height - at;
    const entry& e = entries[static_cast<std::size_t>(row)];
    all = all && std::strcmp(lv_textarea_get_text(lv_obj_get_child(w, 0)), e.title) == 0;
    all = all && std::atoi(lv_label_get_text(lv_obj_get_child(w, 1))) == e.hour.value;
  }
  return all;
}

void a_row_may_move_the_list_while_it_is_shown(crui::obj screen) {
  fill(entries_room - 2);
  pan = 0 * px;
  auto root = crui::mount<meddled>(screen);
  if (!root) return check(false);
  const crui::obj window = root->root();
  check(agrees(window));
  meddles = meddling::jumps;
  pan = row_height * px;  // row 5 comes in, and its handler jumps to row 9
  check(meddles == meddling::none && pan.get() == jump_to * px && agrees(window));
  // The same from update(): the row's fields are set, and its handler moves the list.
  pan = 0 * px;
  meddles = meddling::jumps;
  entries.update(2, [](entry& e) { e.title = "changed"; });
  check(meddles == meddling::none && pan.get() == jump_to * px && agrees(window));
}

// A row that is erased is still in the list while the views hear of it, and every window leaves
// it out for as long: also one that has heard already and is moved by a view told after it, and
// one that a view makes while it hears.
void a_window_moved_during_an_erase_leaves_the_row_out(crui::obj screen) {
  fill(entries_room - 2);
  pan = 0 * px;
  auto told_last = crui::mount<meddled>(screen);
  auto told_first = crui::mount<quiet>(screen);  // the newest watcher hears first
  if (!told_last || !told_first) return check(false);
  meddles = meddling::jumps;
  entries.erase(0);  // the quiet window has followed when the other one's row jumps
  check(meddles == meddling::none && pan.get() == jump_to * px);
  check(agrees(told_first->root()) && agrees(told_last->root()));
}

void a_window_made_during_an_erase_leaves_the_row_out(crui::obj screen) {
  fill(entries_room - 2);
  pan = 0 * px;
  auto root = crui::mount<meddled>(screen);
  if (!root) return check(false);
  meddles = meddling::mounts_a_window;
  entries.erase(0);
  check(meddles == meddling::none && late && agrees(late.root()) && agrees(root->root()));
  late.unmount();
}

// A handler of a row may delete the window while the window sets that row: the pass ends there.
// The last case is a widget that loses its row: it is set from an empty row, and that runs the
// handler.
enum class ending { by_a_move, by_an_update, by_a_row_that_leaves };
constexpr int few = 3;  // fewer rows than the window keeps

void a_row_may_end_its_window(crui::obj screen) {
  for (const ending how : {ending::by_a_move, ending::by_an_update, ending::by_a_row_that_leaves}) {
    const bool by_update = how == ending::by_an_update;
    fill(how == ending::by_a_row_that_leaves ? few : entries_room - 2);
    pan = 0 * px;
    lv_mem_monitor_t before;
    lv_mem_monitor(&before);
    lv_obj_t* holder = lv_obj_create(screen.raw());
    auto root = crui::mount<meddled>(crui::obj{holder});
    if (!root) return check(false);
    to_end = holder;
    meddles = meddling::ends_the_window;
    if (by_update) entries.update(2, [](entry& e) { e.title = "changed"; });
    else pan = row_height * px;
    check(meddles == meddling::none && to_end == nullptr && !root);
    check(lv_mem_test() == LV_RESULT_OK && !entries.telling());
    lv_mem_monitor_t after;
    lv_mem_monitor(&after);
    check(after.free_size == before.free_size);
    entries.update(0, [](entry& e) { e.title = "still a list"; });  // no window hears, none is read
  }
}

// A handler of a row may delete a widget that holds two windows of the list: the second one is
// gone when the first has heard of the change, and the list does not tell it.
void a_row_may_end_the_window_told_next(crui::obj screen) {
  fill(entries_room - 2);
  pan = 0 * px;
  lv_obj_t* holder = lv_obj_create(screen.raw());
  auto told_last = crui::mount<quiet>(crui::obj{holder});
  auto told_first = crui::mount<meddled>(crui::obj{holder});  // the newest watcher hears first
  if (!told_first || !told_last) return check(false);
  to_end = holder;
  meddles = meddling::ends_the_window;
  entries.update(2, [](entry& e) { e.title = "changed"; });
  check(meddles == meddling::none && to_end == nullptr && !told_first && !told_last);
  check(lv_mem_test() == LV_RESULT_OK && !entries.telling());
  entries.erase(0);  // no window hears
}

// crui::each sets its rows with the same step: a handler of a row may delete the widget that
// holds the rows while a row is changed, and while one is built.
constexpr auto listed = crui::group({.size = {320 * px, 160 * px}}, crui::each(entries, &entry::hour, meddling_row));
constexpr int listed_rows = 4;

void a_row_of_each_may_end_its_list(crui::obj screen) {
  for (const bool by_a_new_row : {false, true}) {
    fill(listed_rows);
    lv_mem_monitor_t before;
    lv_mem_monitor(&before);
    lv_obj_t* holder = lv_obj_create(screen.raw());
    auto root = crui::mount<listed>(crui::obj{holder});
    if (!root) return check(false);
    to_end = holder;
    meddles = meddling::ends_the_window;
    if (by_a_new_row) check(entries.push_back({listed_rows, "new"}).has_value());
    else entries.update(2, [](entry& e) { e.title = "changed"; });
    check(meddles == meddling::none && to_end == nullptr && !root);
    check(lv_mem_test() == LV_RESULT_OK && !entries.telling());
    lv_mem_monitor_t after;
    lv_mem_monitor(&after);
    check(after.free_size == before.free_size);
    entries.update(0, [](entry& e) { e.title = "still a list"; });
  }
}

// A row's own constant properties may run a handler too, while the row is built: a text area
// that passes its events on tells the row of its text, and more of the row is set afterwards.
constexpr auto building_row = crui::group(
    {.size = {100 * pct, row_height * px}, .on_value_changed = &meddle},
    crui::textarea({.event_bubble = true, .text = "fixed", .x = 4 * px, .y = 4 * px}),
    crui::label({.text = crui::bind(&entry::title)}));

constexpr auto built_listed =
    crui::group({.size = {320 * px, 160 * px}}, crui::each(entries, &entry::hour, building_row));
constexpr auto built_window = crui::group(
    {.size = {320 * px, 160 * px}},
    crui::each_visible(entries, {.at = crui::bind(pan), .row_size = row_height * px, .rows = kept_rows},
                       building_row));

template <const auto& Tree>
void a_mount_may_lose_its_list(crui::obj screen) {
  fill(listed_rows);
  lv_obj_t* holder = lv_obj_create(screen.raw());
  to_end = holder;
  meddles = meddling::ends_the_window;
  auto root = crui::mount<Tree>(crui::obj{holder});
  check(meddles == meddling::none && to_end == nullptr && !root);
  check(root.error() == crui::mount_error::not_mounted);
  check(lv_mem_test() == LV_RESULT_OK && !entries.telling());
  entries.update(0, [](entry& e) { e.title = "still a list"; });
}

void a_row_that_is_built_may_end_its_list(crui::obj screen) {
  a_mount_may_lose_its_list<built_listed>(screen);
  a_mount_may_lose_its_list<built_window>(screen);
  // And a row that joins a list that stands.
  fill(listed_rows);
  lv_obj_t* holder = lv_obj_create(screen.raw());
  auto root = crui::mount<built_listed>(crui::obj{holder});
  if (!root) return check(false);
  to_end = holder;
  meddles = meddling::ends_the_window;
  check(entries.push_back({listed_rows, "new"}).has_value());
  check(meddles == meddling::none && to_end == nullptr && !root);
  check(lv_mem_test() == LV_RESULT_OK && !entries.telling());
}

// The list must not change while the window sets its rows: a row that goes would take its
// fields from under the widgets. A handler of a row that changes it then breaks the list's own
// precondition. Run as a case of its own (each_visible_violation_*): the program stops.
void a_handler_changes_the_list_while_the_rows_are_set(crui::obj screen, std::string_view how) {
  fill(entries_room - 2);
  pan = 0 * px;
  auto root = crui::mount<meddled>(screen);
  if (!root) return check(false);
  meddles = how == "adds_while_shown" ? meddling::adds_in_front : meddling::erases;
  pan = 2 * row_height * px;
  std::printf("no contract violation\n");
}

// A row outside the window changes: nothing is shown of it, until the window comes to it.
void a_row_outside_the_window_waits(crui::obj screen) {
  fill(entries_room);
  pan = 0 * px;
  auto root = crui::mount<agenda>(screen);
  if (!root) return check(false);
  const crui::obj window = root->root();
  entries.update(20, [](entry& e) { e.title = "later"; });
  for (int i = 0; i < kept_rows; ++i) check(shows(window, i, names[i], i * row_height));
  pan = 20 * row_height * px;
  check(shows(window, 0, "later", 0));
}

// The window is made of its kept rows at the mount; a move builds and deletes nothing.
void a_move_takes_no_memory(crui::obj screen) {
  fill(entries_room);
  pan = 0 * px;
  const std::size_t before_the_mount = free_bytes();
  {
    auto root = crui::mount<agenda>(screen);
    if (!root) return check(false);
    const crui::obj window = root->root();
    // The heap is compared between two passes over the whole list that end where they began.
    const auto pass = [] {
      for (int at = 0; at <= (entries_room - 1) * row_height; at += 7) pan = at * px;
      pan = 0 * px;
    };
    pass();
    const std::size_t after_one_pass = free_bytes();
    pass();
    check(free_bytes() == after_one_pass);
    check(children(window) == kept_rows);
  }
  check(free_bytes() == before_the_mount);
}

// A mount that finds no memory fails, and leaves nothing behind: the state and the list have
// no watcher of it. The steps are coarse on purpose: LVGL's own setter of a position does not
// survive a failed allocation, so a sweep byte by byte stops inside LVGL.
void a_mount_without_memory_fails(crui::obj screen) {
  fill(entries_room);
  pan = 0 * px;
  const std::size_t before = free_bytes();
  int failed = 0;
  for (std::size_t room = 0; room <= heap_steps * heap_step; room += heap_step) {
    full_heap no_room{room};
    auto root = crui::mount<agenda>(screen);
    failed += root ? 0 : 1;
    if (!root) check(root.error() == crui::mount_error::out_of_memory);
  }
  check(failed > 1);
  check(free_bytes() == before && lv_obj_get_child_count(screen.raw()) == 0);
  pan = row_height * px;
  entries.erase(0);
}

// The window goes: the state and the list forget it, and may change.
void the_window_goes_before_its_state_and_list(crui::obj screen) {
  fill(4);
  pan = 0 * px;
  { auto root = crui::mount<agenda>(screen); }
  pan = row_height * px;
  entries.erase(0);
  check(entries.push_back({7, "after"}).has_value());
  check(entries.size() == 4);
}

// Children written before the window's rows keep their places: the rows come after them.
constexpr auto with_a_title = crui::group(
    {.size = {320 * px, 160 * px}},
    crui::label({.text = "today"}),
    crui::each_visible(entries, {.at = crui::bind(pan), .row_size = row_height * px, .rows = 2}, entry_row));

void the_rows_follow_the_children_before_them(crui::obj screen) {
  fill(entries_room);
  pan = row_height * px;
  auto root = crui::mount<with_a_title>(screen);
  if (!root) return check(false);
  const crui::obj window = root->root();
  check(children(window) == 3);
  check(std::strcmp(lv_label_get_text(widget(window, 0)), "today") == 0 && !hidden(widget(window, 0)));
  check(shows(window, 2, "one", 0) && shows(window, 1, "two", row_height));
}

}  // namespace

int main(int argc, char** argv) {
  lv_init();
  lv_test_display_create(320, 240);
  auto screen = crui::screen_active();
  if (argc == 2) {
    a_handler_changes_the_list_while_the_rows_are_set(screen, argv[1]);
    return 0;
  }

  a_long_list_costs_the_kept_rows(screen);
  a_small_move_moves_the_widgets(screen);
  a_row_that_comes_in_takes_the_widgets_of_one_that_left(screen);
  the_ends_of_the_list_are_empty(screen);
  a_change_of_the_list_is_shown(screen);
  a_widget_with_no_row_lets_go_of_its_text(screen);
  the_window_does_not_scroll(screen);
  the_window_stays_when_its_state_lets_go(screen);
  a_row_may_move_the_list_while_it_is_shown(screen);
  a_window_moved_during_an_erase_leaves_the_row_out(screen);
  a_window_made_during_an_erase_leaves_the_row_out(screen);
  a_row_may_end_its_window(screen);
  a_row_may_end_the_window_told_next(screen);
  a_row_of_each_may_end_its_list(screen);
  a_row_that_is_built_may_end_its_list(screen);
  a_row_outside_the_window_waits(screen);
  a_move_takes_no_memory(screen);
  a_mount_without_memory_fails(screen);
  the_window_goes_before_its_state_and_list(screen);
  the_rows_follow_the_children_before_them(screen);

  entries.clear();
  pan.reset();
  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
