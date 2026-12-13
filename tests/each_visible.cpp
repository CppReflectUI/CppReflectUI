// crui::each_visible: a window keeps the widgets of the rows it shows, and a row that comes in
// takes the widgets of one that left. Where the list stands follows a state.

#include <crui/list.hpp>
#include <crui/crui.hpp>

#include "check.hpp"

#include <cstring>

namespace {

using namespace crui::units;

//! [window]
struct entry {
  int hour;
  const char* title;
};

constexpr int entries_room = 40;
constexpr int row_height = 40;
constexpr int kept_rows = 5;  // four rows fit the window, and its edges cut one more while it moves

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
    // A label keeps a copy of its text, as long as the text, so the heap is compared between
    // two passes over the whole list that end where they began.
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

int main() {
  lv_init();
  lv_test_display_create(320, 240);
  auto screen = crui::screen_active();

  a_long_list_costs_the_kept_rows(screen);
  a_small_move_moves_the_widgets(screen);
  a_row_that_comes_in_takes_the_widgets_of_one_that_left(screen);
  the_ends_of_the_list_are_empty(screen);
  a_change_of_the_list_is_shown(screen);
  a_row_outside_the_window_waits(screen);
  a_move_takes_no_memory(screen);
  the_window_goes_before_its_state_and_list(screen);
  the_rows_follow_the_children_before_them(screen);

  entries.clear();
  pan.reset();
  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
