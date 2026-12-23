// crui::shown with .enter_back and .leave_back: a change to a value that comes before the one shown, in the
// order the enum declares them, plays the transitions of the way back. Without them it plays the
// transitions of the way forward.
//
//   shown_direction <forward half way.png> <back half way.png> <from the top half way.png>

#include <crui/crui.hpp>
#include <crui/shown.hpp>

#include "check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace {

using namespace crui::units;

constexpr std::int32_t width = 200;

enum class step { one, two, three, top };
constinit crui::state<step> current{step::one};
constinit crui::state<step> plain{step::one};

constexpr lv_color_t red{.blue = 40, .green = 40, .red = 220};
constexpr lv_color_t green{.blue = 40, .green = 200, .red = 40};
constexpr lv_color_t blue{.blue = 220, .green = 60, .red = 40};
constexpr lv_color_t yellow{.blue = 30, .green = 210, .red = 230};

template <const lv_color_t& Color>
constexpr auto page_of_color(const char* text) {
  return crui::column({.size = {width * px, 100 * px}, .style = {.bg_color = crui::raw(Color), .bg_opa = crui::raw(crui::opa::cover)}},
                    crui::label({.text = text, .style = crui::contrast_unchecked<"the pictures tell the pages apart by these colors">}));
}
constexpr auto page_one = page_of_color<red>("one");
constexpr auto page_two = page_of_color<green>("two");
constexpr auto page_three = page_of_color<blue>("three");
constexpr auto page_top = page_of_color<yellow>("top");

// The pages travel half the width, so that a picture half way through shows which page is on top and how far each one is:
// forward the new page covers the old one, back the old one is covered by the new one.
constexpr auto in_forward = crui::transition({.x = {width / 2 * px, 0 * px}}, 200 * ms);
constexpr auto out_forward = crui::transition({.x = {0 * px, -width / 2 * px}}, 200 * ms);
constexpr auto in_back = crui::transition({.x = {-width / 2 * px, 0 * px}}, 200 * ms);
constexpr auto out_back = crui::transition({.x = {0 * px, width * px}}, 200 * ms);
// The page that comes from the top, whatever the way.
constexpr auto from_top = crui::transition({.y = {-100 * px, 0 * px}}, 200 * ms);
constexpr auto to_top = crui::transition({.y = {0 * px, -100 * px}}, 200 * ms);

constexpr auto both_ways = crui::group({.size = {width * px, 100 * px}},
                                     crui::shown(current,
                                               {.enter = in_forward, .leave = out_forward, .enter_back = in_back, .leave_back = out_back},
                                               crui::is<step::one>(page_one), crui::is<step::two>(page_two), crui::is<step::three>(page_three),
                                               crui::is<step::top>(page_top, {.enter = from_top, .leave = to_top})));

// Only the transitions of the way forward: the way back plays them too.
constexpr auto one_way = crui::group({.size = {width * px, 100 * px}},
                                   crui::shown(plain, {.enter = in_forward, .leave = out_forward}, crui::is<step::one>(page_one),
                                             crui::is<step::two>(page_two), crui::is<step::three>(page_three), crui::is<step::top>(page_top)));

std::size_t pages_in(lv_obj_t* holder) {
  std::size_t n = 0;
  for (std::uint32_t i = 0; i < lv_obj_get_child_count(holder); ++i)
    if (lv_obj_get_child_count(lv_obj_get_child(holder, static_cast<std::int32_t>(i))) > 0) ++n;
  return n;
}

lv_obj_t* root_of(lv_obj_t* holder, std::string_view text) {
  for (std::uint32_t i = 0; i < lv_obj_get_child_count(holder); ++i) {
    lv_obj_t* root = lv_obj_get_child(holder, static_cast<std::int32_t>(i));
    if (lv_obj_get_child_count(root) > 0 && std::string_view{lv_label_get_text(lv_obj_get_child(root, 0))} == text) return root;
  }
  return nullptr;
}

void forward_comes_in_from_the_right(crui::obj screen, const char* picture) {
  current = step::one;
  auto w = crui::mount<both_ways>(screen);
  check(w.has_value());
  lv_obj_t* holder = w.root().raw();
  current = step::two;
  crui::settle();
  lv_obj_t* one = root_of(holder, "one");
  lv_obj_t* two = root_of(holder, "two");
  check(one != nullptr && two != nullptr);
  lv_test_wait(5);  // LVGL sets the first value at its next step
  check(lv_obj_get_x(two) > width / 4 && lv_obj_get_x(one) <= 0 && lv_obj_get_x(one) > -width / 4);  // two comes from the right
  lv_test_wait(95);
  check(lv_obj_get_x(two) > 0 && lv_obj_get_x(two) < width && lv_obj_get_x(one) < 0 && lv_obj_get_x(one) > -width / 2);
  check(lv_test_screenshot_compare(picture) == LV_TEST_SCREENSHOT_RESULT_PASSED);
  lv_test_wait(250);
  check(pages_in(holder) == 1 && lv_obj_get_x(root_of(holder, "two")) == 0);
}

void back_comes_in_from_the_left(crui::obj screen, const char* picture) {
  current = step::two;
  auto w = crui::mount<both_ways>(screen);
  lv_obj_t* holder = w.root().raw();
  current = step::one;
  crui::settle();
  lv_obj_t* one = root_of(holder, "one");
  lv_obj_t* two = root_of(holder, "two");
  check(one != nullptr && two != nullptr);
  lv_test_wait(5);
  check(lv_obj_get_x(one) < -width / 4 && lv_obj_get_x(two) >= 0 && lv_obj_get_x(two) < width / 4);  // one comes from the left
  lv_test_wait(95);
  check(lv_obj_get_x(one) < 0 && lv_obj_get_x(one) > -width && lv_obj_get_x(two) > 0 && lv_obj_get_x(two) < width);
  check(lv_test_screenshot_compare(picture) == LV_TEST_SCREENSHOT_RESULT_PASSED);
  lv_test_wait(250);
  check(pages_in(holder) == 1 && lv_obj_get_x(root_of(holder, "one")) == 0);
}

// The direction is the order of the enumerators, whatever the distance: three to one is back, one to three is forward.
void the_order_of_the_values_is_the_direction(crui::obj screen) {
  current = step::three;
  auto w = crui::mount<both_ways>(screen);
  lv_obj_t* holder = w.root().raw();
  current = step::one;
  crui::settle();
  lv_test_wait(5);
  check(lv_obj_get_x(root_of(holder, "one")) < -width / 4);
  lv_test_wait(250);
  current = step::three;
  crui::settle();
  lv_test_wait(5);
  check(lv_obj_get_x(root_of(holder, "three")) > width / 4);
  lv_test_wait(250);
  // The same value again changes nothing.
  current = step::three;
  crui::settle();
  check(pages_in(holder) == 1);
}

// Without transitions for the way back, the way back plays the ones of the way forward.
void without_back_transitions_the_way_back_plays_the_forward_ones(crui::obj screen) {
  plain = step::two;
  auto w = crui::mount<one_way>(screen);
  lv_obj_t* holder = w.root().raw();
  plain = step::one;
  crui::settle();
  lv_test_wait(5);
  check(lv_obj_get_x(root_of(holder, "one")) > width / 4 && lv_obj_get_x(root_of(holder, "two")) <= 0);  // from the right
  lv_test_wait(250);
  check(pages_in(holder) == 1);
}

// A change back while a page comes in turns it round: the page that came in leaves on the way back.
void a_change_while_a_page_comes_in(crui::obj screen) {
  current = step::one;
  auto w = crui::mount<both_ways>(screen);
  lv_obj_t* holder = w.root().raw();
  current = step::two;
  crui::settle();
  lv_test_wait(80);
  lv_obj_t* two = root_of(holder, "two");
  const std::int32_t two_at = lv_obj_get_x(two);
  check(two_at > 0 && two_at < width);
  current = step::one;  // back, while two comes in
  crui::settle();
  lv_test_wait(20);
  check(lv_obj_get_x(two) > two_at);  // two leaves to the right, from where it stood
  lv_test_wait(300);
  check(pages_in(holder) == 1 && root_of(holder, "one") != nullptr && lv_obj_get_x(root_of(holder, "one")) == 0);
}

// A page with transitions of its own takes them whatever the way: top comes from the top, also forward,
// and leaves to the top, also back. The pages beside it keep the ones of crui::shown.
void an_arm_has_its_own_transitions(crui::obj screen, const char* picture) {
  current = step::one;
  auto w = crui::mount<both_ways>(screen);
  lv_obj_t* holder = w.root().raw();
  current = step::top;
  crui::settle();
  lv_test_wait(5);
  lv_obj_t* top = root_of(holder, "top");
  lv_obj_t* one = root_of(holder, "one");
  check(top != nullptr && one != nullptr);
  check(lv_obj_get_y(top) < -width / 4 && lv_obj_get_x(top) == 0);  // from the top
  lv_test_wait(95);
  check(lv_obj_get_y(top) > -100 && lv_obj_get_y(top) < 0 && lv_obj_get_x(one) < 0 && lv_obj_get_x(one) > -width / 2);  // one leaves sideways
  check(lv_test_screenshot_compare(picture) == LV_TEST_SCREENSHOT_RESULT_PASSED);
  lv_test_wait(250);
  check(pages_in(holder) == 1 && lv_obj_get_y(root_of(holder, "top")) == 0);
  current = step::two;  // back, from the top page: it leaves to the top, two comes in from the left
  crui::settle();
  lv_test_wait(5);
  top = root_of(holder, "top");
  check(top != nullptr && lv_obj_get_x(top) == 0 && lv_obj_get_y(top) <= 0);
  check(lv_obj_get_x(root_of(holder, "two")) < -width / 4);
  lv_test_wait(300);
  check(pages_in(holder) == 1 && root_of(holder, "two") != nullptr);
}

// The page of its own turns round where it stands: it came in from the top, and goes back to the top.
void an_arm_page_turns_round(crui::obj screen) {
  current = step::one;
  auto w = crui::mount<both_ways>(screen);
  lv_obj_t* holder = w.root().raw();
  current = step::top;
  crui::settle();
  lv_test_wait(80);
  lv_obj_t* top = root_of(holder, "top");
  const std::int32_t at = lv_obj_get_y(top);
  check(at > -100 && at < 0);
  current = step::one;
  crui::settle();
  lv_test_wait(20);
  check(root_of(holder, "top") == top && lv_obj_get_y(top) < at);  // on its way back up
  lv_test_wait(300);
  check(pages_in(holder) == 1 && root_of(holder, "one") != nullptr);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 4) {
    std::printf("usage: shown_direction <forward half way.png> <back half way.png> <from the top half way.png>\n");
    return 2;
  }
  lv_init();
  lv_display_t* display = lv_test_display_create(width, 100);
  lv_display_set_theme(display, nullptr);
  lv_display_add_event_cb(display, &crui::detail::drain_deferred, LV_EVENT_REFR_START, nullptr);
  auto screen = crui::screen_active();

  forward_comes_in_from_the_right(screen, argv[1]);
  back_comes_in_from_the_left(screen, argv[2]);
  the_order_of_the_values_is_the_direction(screen);
  without_back_transitions_the_way_back_plays_the_forward_ones(screen);
  a_change_while_a_page_comes_in(screen);
  an_arm_has_its_own_transitions(screen, argv[3]);
  an_arm_page_turns_round(screen);

  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
