// A captureless lambda as an event handler of a constexpr tree: written in the tree, passed
// through a part that constrains it with crui::tree_handler, and in a part whose state is a
// template argument. A capturing lambda is refused (tests/fail/handler_capturing_lambda.cpp).

#include <crui/crui.hpp>

#include "check.hpp"

#include <type_traits>

namespace {

using namespace crui::units;

int taps = 0;
int seen_code = 0;
constinit crui::state<crui::counter> taps_counted{crui::counter{}};

// A part that takes any handler of an event, as the page docs/concepts.md shows.
constexpr auto tap_button(crui::tree_handler auto clicked) {
  return crui::button({.id = "tap", .ext_click_area = 24, .on_clicked = clicked})[crui::label({.text = "Tap"})];
}

// A part whose state is a template argument: its handlers need no capture.
template <crui::dependency auto& Count>
constexpr auto counting_button() {
  return crui::button({.id = "count", .ext_click_area = 24, .on_clicked = [] { Count.update([](crui::counter c) { return ++c; }); }})[
      crui::label({.text = crui::bind(Count, "{}")})];
}

// The part of the README: handlers through crui::tree_handler, a state by reference.
constinit crui::state<crui::counter> copies{crui::counter{5}};
constexpr auto spin_box(const char* name, const crui::dependency auto& count, crui::tree_handler auto fewer,
                        crui::tree_handler auto more) {
  return crui::row[crui::label({.text = name}), crui::button({.id = "fewer", .ext_click_area = 24, .on_clicked = fewer}),
                 crui::label({.text = crui::bind(count, "{}")}), crui::button({.id = "more", .ext_click_area = 24, .on_clicked = more})];
}
constexpr auto spun = spin_box("Copies", copies, [] { --copies; }, [] { ++copies; });

constexpr auto in_the_tree = crui::button({.id = "direct", .ext_click_area = 24, .on_clicked = [] { ++taps; }});
constexpr auto with_the_event = crui::button({.id = "event", .ext_click_area = 24, .on_pressed = [](crui::event e) { seen_code = e.code(); }});
constexpr auto through_a_part = tap_button([] { ++taps; });
constexpr auto function_pointer = tap_button(+[] { ++taps; });
constexpr auto by_a_state = counting_button<taps_counted>();

constexpr auto all = crui::column({})[in_the_tree, with_the_event, through_a_part, by_a_state, spun];

// The handler is a plain function pointer in the tree: no allocation, nothing stored.
static_assert(std::is_same_v<decltype(in_the_tree.p.on_clicked), crui::arg<crui::handler>>);

void fires(crui::obj screen) {
  auto root = crui::mount<all>(screen);
  check(root.has_value());
  if (!root) return;

  taps = 0;
  lv_obj_send_event(root->get<"direct">().raw(), LV_EVENT_CLICKED, nullptr);
  check(taps == 1);
  lv_obj_send_event(root->get<"tap">().raw(), LV_EVENT_CLICKED, nullptr);
  check(taps == 2);

  lv_obj_send_event(root->get<"event">().raw(), LV_EVENT_PRESSED, nullptr);
  check(seen_code == LV_EVENT_PRESSED);

  taps_counted = crui::counter{};
  lv_obj_send_event(root->get<"count">().raw(), LV_EVENT_CLICKED, nullptr);
  lv_obj_send_event(root->get<"count">().raw(), LV_EVENT_CLICKED, nullptr);
  check(taps_counted.get() == crui::counter{2});
  taps_counted.reset();

  lv_obj_send_event(root->get<"more">().raw(), LV_EVENT_CLICKED, nullptr);
  lv_obj_send_event(root->get<"more">().raw(), LV_EVENT_CLICKED, nullptr);
  lv_obj_send_event(root->get<"fewer">().raw(), LV_EVENT_CLICKED, nullptr);
  check(copies.get() == crui::counter{6});
  copies.reset();
}

}  // namespace

int main() {
  lv_init();
  lv_test_display_create(320, 240);
  fires(crui::screen_active());
  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
