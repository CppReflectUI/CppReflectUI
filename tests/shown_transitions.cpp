// crui::shown with .enter and .leave: the new page is built in a free slot before the old one
// leaves, a page asked for again while it leaves comes back from where it stands, and a leaving
// page takes no clicks. And pages of other files (crui::page), whose slots come from LVGL's heap.
#include <crui/crui.hpp>
#include <crui/shown.hpp>

#include "check.hpp"
#include "full_heap.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

namespace {

using namespace crui::units;

constexpr std::int32_t width = 200;

enum class sub { none, a, b, c };
constinit crui::state<sub> current{sub::none};

int clicks_on_a = 0;
void click_a() { ++clicks_on_a; }

constexpr auto page_a = crui::column({.size = {width * px, 100 * px}})[
    crui::label({.text = "a"}), crui::button({.size = {width * px, 60 * px}, .on_clicked = &click_a})];
constexpr auto page_b = crui::column({.size = {width * px, 100 * px}})[crui::label({.text = "b"})];
constexpr auto page_c = crui::column({.size = {width * px, 100 * px}})[crui::label({.text = "c"})];

int a_built = 0;
std::string order;  // what ran for page a: s for .on_shown, f for .on_front
void on_a(crui::held<page_a>) {
  ++a_built;
  order += 's';
}
void front_a(crui::held<page_a> page) {
  check(page.has_value());
  order += 'f';
}

constexpr auto slide_in = crui::transition({.x = {width * px, 0 * px}}, 200 * ms);
constexpr auto slide_out = crui::transition({.x = {0 * px, width * px}}, 200 * ms);

constexpr auto sliding = crui::group({.size = {width * px, 100 * px}})[
    crui::shown(current, {.enter = slide_in, .leave = slide_out})[
        crui::is<sub::none>(),
        crui::is<sub::a>(page_a, {.on_shown = &on_a, .on_front = &front_a}),
        crui::is<sub::b>(page_b),
        crui::is<sub::c>(page_c)]];

// The pages under the holder: their roots, without the glass, which is a plain widget with no child.
std::size_t pages_in(lv_obj_t* holder) {
  std::size_t n = 0;
  for (std::uint32_t i = 0; i < lv_obj_get_child_count(holder); ++i)
    if (lv_obj_get_child_count(lv_obj_get_child(holder, static_cast<std::int32_t>(i))) > 0) ++n;
  return n;
}

lv_obj_t* root_of(lv_obj_t* holder, std::string_view text) {
  for (std::uint32_t i = 0; i < lv_obj_get_child_count(holder); ++i) {
    lv_obj_t* root = lv_obj_get_child(holder, static_cast<std::int32_t>(i));
    if (lv_obj_get_child_count(root) > 0 && std::string_view{lv_label_get_text(lv_obj_get_child(root, 0))} == text)
      return root;
  }
  return nullptr;
}

std::size_t heap_used() {
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  return m.total_size - m.free_size;
}

// The new page is built before the old one leaves; both are alive until the leave ends.
void slides_between_pages(crui::obj screen) {
  current = sub::a;
  auto w = crui::mount<sliding>(screen);
  check(w.has_value());
  lv_obj_t* holder = w.root().raw();
  check(pages_in(holder) == 1);
  current = sub::b;
  crui::settle();
  check(pages_in(holder) == 2);
  lv_obj_t* a = root_of(holder, "a");
  lv_obj_t* b = root_of(holder, "b");
  check(a != nullptr && b != nullptr);
  lv_test_wait(100);
  check(lv_obj_get_x(a) > 0 && lv_obj_get_x(a) < width && lv_obj_get_x(b) > 0 && lv_obj_get_x(b) < width);
  lv_test_wait(150);
  check(pages_in(holder) == 1 && root_of(holder, "a") == nullptr && lv_obj_get_x(root_of(holder, "b")) == 0);
  // To nothing: the page leaves, and nothing comes in.
  current = sub::none;
  crui::settle();
  check(pages_in(holder) == 1);
  lv_test_wait(250);
  check(pages_in(holder) == 0);
}

// A page asked for again while it leaves turns round where it stands, and is not built again.
void comes_back_while_it_leaves(crui::obj screen) {
  current = sub::a;
  a_built = 0;
  order.clear();
  auto w = crui::mount<sliding>(screen);
  lv_obj_t* holder = w.root().raw();
  current = sub::b;
  crui::settle();
  lv_test_wait(100);
  lv_obj_t* a = root_of(holder, "a");
  const std::int32_t a_at = lv_obj_get_x(a);
  current = sub::a;
  crui::settle();
  check(a_built == 1 && root_of(holder, "a") == a);  // the same widgets
  check(order == "sff");  // built: .on_shown, then .on_front; back to the front: .on_front alone
  lv_test_wait(20);
  check(lv_obj_get_x(a) < a_at);  // on its way back
  lv_test_wait(300);
  check(pages_in(holder) == 1 && root_of(holder, "a") == a && lv_obj_get_x(a) == 0);
}

// A third page while two are alive: the leaving one is cut, the entering one leaves from where it
// stands, and the third comes in. Never more than two pages.
void a_third_page_cuts_the_leaving_one(crui::obj screen) {
  current = sub::a;
  auto w = crui::mount<sliding>(screen);
  lv_obj_t* holder = w.root().raw();
  current = sub::b;
  crui::settle();
  lv_test_wait(100);
  lv_obj_t* b = root_of(holder, "b");
  const std::int32_t b_at = lv_obj_get_x(b);
  current = sub::c;
  crui::settle();
  check(pages_in(holder) == 2 && root_of(holder, "a") == nullptr && root_of(holder, "b") == b);
  lv_test_wait(20);
  check(lv_obj_get_x(b) > b_at);  // b leaves to the right, from where it stood
  lv_test_wait(300);
  check(pages_in(holder) == 1 && root_of(holder, "c") != nullptr);
}

// A tap on a leaving page reaches nothing of it.
void a_leaving_page_takes_no_clicks(crui::obj screen) {
  lv_test_indev_create_all();
  current = sub::a;
  clicks_on_a = 0;
  auto w = crui::mount<sliding>(screen);
  lv_obj_t* holder = w.root().raw();
  lv_refr_now(nullptr);
  lv_area_t at;
  lv_obj_get_coords(lv_obj_get_child(root_of(holder, "a"), 1), &at);
  lv_test_mouse_click_at((at.x1 + at.x2) / 2, (at.y1 + at.y2) / 2);
  check(clicks_on_a == 1);
  current = sub::none;
  crui::settle();
  lv_test_wait(20);
  lv_obj_get_coords(lv_obj_get_child(root_of(holder, "a"), 1), &at);
  lv_test_mouse_click_at(std::min<std::int32_t>(at.x1 + 5, width - 1), (at.y1 + at.y2) / 2);
  check(clicks_on_a == 1);
  lv_test_wait(300);
}

// With a transition both pages are alive during it: the heap holds two pages at its peak.
void the_peak_holds_two_pages(crui::obj screen) {
  current = sub::none;
  auto w = crui::mount<sliding>(screen);
  const std::size_t base = heap_used();
  current = sub::a;
  crui::settle();
  lv_test_wait(250);
  const std::size_t with_a = heap_used() - base;
  current = sub::b;
  crui::settle();
  const std::size_t both = heap_used() - base;
  check(both > with_a);  // b is built while a still leaves
  lv_test_wait(250);
}

// ---- pages from other files ----

enum class screen_page { first, second };
constinit crui::state<screen_page> current_page{screen_page::first};

constexpr auto first_ui = crui::column({.size = {width * px, 100 * px}})[crui::label({.id = "title", .text = "first"})];
constexpr auto second_ui = crui::column({.size = {width * px, 100 * px}})[
    crui::label({.id = "title", .text = "second"}), crui::label({.id = "extra", .text = "more"})];

int second_shown = 0;
int second_front = 0;
void on_second(crui::held<second_ui> page) {
  ++second_shown;
  check(second_front == second_shown - 1);  // .on_shown runs before .on_front
  check(page.has_value() && std::string_view{lv_label_get_text(page->get<"extra">().raw())} == "more");
}
void front_second(crui::held<second_ui> page) {
  ++second_front;
  check(page.has_value());
}

// What another file would hold: the pages, defined there and declared where they are shown.
constinit const crui::page first_page = crui::page_of<first_ui>;
constinit const crui::page second_page = crui::page_of<second_ui, {.on_shown = &on_second, .on_front = &front_second}>;

constexpr auto pages_window = crui::group({.size = {width * px, 100 * px}})[
    crui::shown(current_page)[crui::is<screen_page::first>(first_page), crui::is<screen_page::second>(second_page)]];

static_assert(crui::page_of<first_ui>.size == sizeof(crui::mounted<first_ui>) && crui::page_of<second_ui>.align == alignof(crui::mounted<second_ui>));

// The slots of pages of other files come from LVGL's heap at mount, as one block, and go with
// the tree. A switch takes nothing more.
void pages_of_other_files(crui::obj screen) {
  current_page = screen_page::first;
  second_shown = 0;
  second_front = 0;
  const std::size_t before = heap_used();
  {
    auto w = crui::mount<pages_window>(screen);
    check(w.has_value());
    current_page = screen_page::second;
    crui::settle();
    check(second_shown == 1);
    const std::size_t with_second = heap_used();
    current_page = screen_page::first;
    crui::settle();
    current_page = screen_page::second;
    crui::settle();
    check(second_shown == 2 && second_front == 2 && heap_used() == with_second);
  }
  check(heap_used() == before);
}

// Without room for the block of slots the mount fails, as for any other lack of memory.
void no_room_for_the_slots(crui::obj screen) {
  lv_log_register_print_cb([](lv_log_level_t, const char*) {});
  crui::mounted<pages_window> w;
  bool failed = false;
  for (std::size_t room = 0; room < 4096 && !failed; room += 8) {
    full_heap full{room};
    auto r = w.mount(screen);
    failed = !r.has_value() && r.error() == crui::mount_error::out_of_memory;
    if (r.has_value()) w.unmount();
  }
  check(failed);
  lv_log_register_print_cb(nullptr);
}

// A transition made at run time, from values the compiler cannot fold.
void a_transition_at_run_time(int argc) {
  const std::int32_t from = 100 + argc;
  const auto t = crui::transition({.y = {from * px, 0 * px}}, (150 + argc) * ms);
  check(t.from == from && t.to == 0 && t.ms == static_cast<std::uint32_t>(150 + argc) && t.step != nullptr);
  check(t.step != slide_in.step);  // y, not x
}

// A page that leaves along one axis and comes in along the other, kept in between: it comes in with the
// position of the axis it does not move at rest, not where the leave stopped.
constexpr auto lift_out = crui::transition({.y = {0 * px, -100 * px}}, 200 * ms);
constexpr auto crossing = crui::group({.size = {width * px, 100 * px}})[
    crui::shown(current, {.alive = 3, .enter = slide_in, .leave = slide_out})[
        crui::is<sub::none, sub::c>(), crui::is<sub::a>(page_a, {.leave = lift_out}), crui::is<sub::b>(page_b)]];

void a_page_that_changes_axis_rests_at_zero(crui::obj screen) {
  current = sub::none;
  auto w = crui::mount<crossing>(screen);
  lv_obj_t* holder = w.root().raw();
  current = sub::a;
  crui::settle();
  lv_test_wait(100);  // a enters along x and is cut half way
  lv_obj_t* a = root_of(holder, "a");
  current = sub::b;   // a leaves along y from there
  crui::settle();
  lv_test_wait(400);
  current = sub::a;   // and comes back along x
  crui::settle();
  lv_test_wait(400);
  check(root_of(holder, "a") == a && lv_obj_get_x(a) == 0 && lv_obj_get_y(a) == 0);
}

}  // namespace

int main(int argc, char**) {
  lv_init();
  lv_display_t* display = lv_test_display_create(320, 240);
  lv_display_set_theme(display, nullptr);
  lv_display_add_event_cb(display, &crui::detail::drain_deferred, LV_EVENT_REFR_START, nullptr);
  auto screen = crui::screen_active();

  slides_between_pages(screen);
  comes_back_while_it_leaves(screen);
  a_third_page_cuts_the_leaving_one(screen);
  a_leaving_page_takes_no_clicks(screen);
  a_page_that_changes_axis_rests_at_zero(screen);
  the_peak_holds_two_pages(screen);
  pages_of_other_files(screen);
  no_room_for_the_slots(screen);
  a_transition_at_run_time(argc);

  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
