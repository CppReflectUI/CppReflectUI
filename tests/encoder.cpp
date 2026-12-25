// crui::encoder: a knob or a bezel fed by the platform through a queue in the object. A turn moves
// the focus, a press clicks or edits the focused widget, and a widget that takes turns gets them
// instead (`.on_turned`, crui::turned).
#include <crui/crui.hpp>
#include <crui/encoder.hpp>
#include <crui/shown.hpp>

#include "check.hpp"

#include <cstdint>
#include <cstdio>
#include <type_traits>
#include <utility>

namespace {

using namespace crui::units;

int clicks = 0;
void clicked() { ++clicks; }

//! [handler]
// The steps a ring got: clockwise is positive.
crui::state<crui::counter> volume{crui::counter{40}};
void ring_turned(crui::counter steps) {
  volume.update([&](crui::counter v) { return crui::counter{v.value + 5 * steps.value}; });
}
//! [handler]

//! [wait]
// A task that waits for the next turn of a widget.
int waited = 0;
crui::counter waited_for{};
crui::task<> wait_for_a_turn(crui::obj dial) {
  waited_for = co_await crui::turned(dial);
  ++waited;
}
//! [wait]

constexpr auto ui = crui::column(
    {.size = {320 * px, 240 * px}},
    crui::button({.id = "first", .ext_click_area = 4, .size = {100 * px, 40 * px}, .on_clicked = &clicked}, crui::label({.text = "First"})),
    crui::button({.id = "second", .ext_click_area = 4, .size = {100 * px, 40 * px}}, crui::label({.text = "Second"})),
    crui::slider({.id = "level", .ext_click_area = 14, .range = {0, 100}, .size = {200 * px, 20 * px}}),
    crui::box({.id = "ring", .size = {40 * px, 40 * px}, .on_turned = &ring_turned}),
    crui::box({.id = "dial", .size = {40 * px, 40 * px}}));

// Two pages: the dial page takes the turns, the list page leaves them to the focus.
enum class page { dial, list };
constinit crui::state<page> at{page::dial};
int dial_turns = 0;
void dial_turned(crui::counter steps) { dial_turns += steps.value; }
constexpr auto dial_page = crui::group({.on_turned = &dial_turned});
constexpr auto list_page = crui::column(
    crui::button({.id = "one", .ext_click_area = 4, .size = {100 * px, 40 * px}}), crui::button({.id = "two", .ext_click_area = 4, .size = {100 * px, 40 * px}}));
constexpr crui::duration slide = 200 * ms;
constexpr auto pages = crui::group(
    {.size = {320 * px, 240 * px}},
    crui::shown(
        at, {.enter = crui::transition({.x = {320 * px, 0 * px}}, slide), .leave = crui::transition({.x = {0 * px, -320 * px}}, slide)},
        crui::is<page::dial>(dial_page), crui::is<page::list>(list_page)));

constinit crui::frame<320, 240> frame;

// The deduced encoder has a queue of 8; the largest takes 64 samples.
static_assert(std::is_same_v<decltype(crui::encoder{std::declval<crui::display&>()}), crui::encoder<8>>);
static_assert(crui::detail::encoder_capacity<64> && !crui::detail::encoder_capacity<65> && !crui::detail::encoder_capacity<0>);
static_assert(!std::is_copy_constructible_v<crui::encoder<>> && !std::is_move_constructible_v<crui::encoder<>>);

lv_obj_t* focused() { return lv_group_get_focused(lv_group_get_default()); }
void hide(crui::obj o) { lv_obj_set_hidden(o.raw(), true); }
void show(crui::obj o) { lv_obj_set_hidden(o.raw(), false); }

// With no widget that takes turns, a turn moves the focus: forward, and back.
template <class Root>
void a_turn_moves_the_focus(crui::application& app, crui::encoder<>& knob, Root& root) {
  lv_group_focus_obj(root.template get<"first">().raw());
  check(knob.turn(crui::counter{1}));
  app.step();
  check(focused() == root.template get<"second">().raw());
  check(knob.turn(crui::counter{1}));
  app.step();
  check(focused() == root.template get<"level">().raw());
  check(knob.turn(crui::counter{-2}));
  app.step();
  check(focused() == root.template get<"first">().raw());
  check(knob.turn(crui::counter{0}));  // no turn: nothing is queued
  app.step();
  check(focused() == root.template get<"first">().raw());
}

// A press and a release click the focused button, also both before LVGL reads.
template <class Root>
void a_press_clicks_the_focused_button(crui::application& app, crui::encoder<>& knob, Root& root) {
  lv_group_focus_obj(root.template get<"first">().raw());
  clicks = 0;
  check(knob.press() && knob.release());
  app.step();
  check(clicks == 1);
}

// A press on a slider starts its edit: turns change its value, and a press ends the edit.
template <class Root>
void a_press_edits_a_slider(crui::application& app, crui::encoder<>& knob, Root& root) {
  auto level = root.template get<"level">();
  lv_slider_set_value(level.raw(), 50, LV_ANIM_OFF);
  lv_group_focus_obj(level.raw());
  check(knob.press() && knob.release());
  app.step();
  check(lv_group_get_editing(lv_group_get_default()));
  check(knob.turn(crui::counter{3}));
  app.step();
  check(level.template get<"value">() == 53);
  check(focused() == level.raw());
  check(knob.press() && knob.release());
  app.step();
  check(!lv_group_get_editing(lv_group_get_default()));
}

// A widget with `.on_turned` gets the turns, with their sign, and the focus stays. Hidden, it gets none.
template <class Root>
void a_widget_takes_the_turns(crui::application& app, crui::encoder<>& knob, Root& root) {
  auto ring = root.template get<"ring">();
  show(ring);
  lv_group_focus_obj(root.template get<"first">().raw());
  volume.set(crui::counter{40});
  check(knob.turn(crui::counter{2}));
  app.step();
  check(volume.get().value == 50);
  check(knob.turn(crui::counter{-3}));
  app.step();
  check(volume.get().value == 35);
  check(focused() == root.template get<"first">().raw());

  hide(ring);
  check(knob.turn(crui::counter{1}));
  app.step();
  check(volume.get().value == 35);
  check(focused() == root.template get<"second">().raw());
}

// A page that leaves takes no turn: while the list slides in over the dial page, a turn moves the focus
// on the list, and the dial's handler is not run. Before the change of page, and after the way back, the
// dial takes the turns.
void a_leaving_page_takes_no_turn(crui::application& app, crui::encoder<>& knob, crui::display& display) {
  at = page::dial;
  auto root = crui::mount<pages>(display.screen());
  check(static_cast<bool>(root));
  app.advance(40 * ms), app.step();
  dial_turns = 0;
  check(knob.turn(crui::counter{1}));
  app.step();
  check(dial_turns == 1);

  at = page::list;
  app.advance(40 * ms), app.step();  // the list is built and slides in; the dial page still stands
  lv_obj_t* before = focused();
  check(knob.turn(crui::counter{1}));
  app.step();
  check(dial_turns == 1);
  check(focused() != before);

  at = page::dial;
  for (int i = 0; i < 30; ++i) app.advance(20 * ms), app.step();  // past both slides
  check(knob.turn(crui::counter{2}));
  app.step();
  check(dial_turns == 3);
}

// A task that waits on a widget takes one turn; the next one moves the focus again. Of two widgets that
// take turns, the later child wins.
template <class Root>
void a_task_waits_for_a_turn(crui::application& app, crui::encoder<>& knob, Root& root) {
  auto dial = root.template get<"dial">();
  lv_group_focus_obj(root.template get<"first">().raw());
  waited = 0;
  check(crui::spawn(wait_for_a_turn(dial), dial));
  check(knob.turn(crui::counter{-4}));
  app.step();
  check(waited == 1 && waited_for.value == -4);
  check(focused() == root.template get<"first">().raw());
  check(knob.turn(crui::counter{1}));
  app.step();
  check(waited == 1);
  check(focused() == root.template get<"second">().raw());

  show(root.template get<"ring">());  // the ring takes turns, and the dial after it does while a task waits
  volume.set(crui::counter{40});
  check(crui::spawn(wait_for_a_turn(dial), dial));
  check(knob.turn(crui::counter{1}));
  app.step();
  check(waited == 2 && volume.get().value == 40);
  check(knob.turn(crui::counter{1}));
  app.step();
  check(waited == 2 && volume.get().value == 45);
  hide(root.template get<"ring">());
}

// A handler given at run time takes the turns as one of a tree does.
int set_turns = 0;
template <class Root>
void a_handler_set_at_run_time(crui::application& app, crui::encoder<>& knob, Root& root) {
  auto second = root.template get<"second">();
  second.set({.on_turned = [](crui::counter steps) { set_turns += steps.value; }});
  check(knob.turn(crui::counter{-3}));
  app.step();
  check(set_turns == -3);
}

// A turn as an arm of crui::first, with a handler that takes the steps.
int first_result = 0;
crui::task<> turn_or_sleep(crui::obj dial) {
  first_result = co_await crui::first(crui::turned(dial).then([](crui::counter steps) { return steps.value; }),
                                      crui::sleep(1000 * ms).then([] { return 100; }));
}
template <class Root>
void a_turn_is_an_arm_of_first(crui::application& app, crui::encoder<>& knob, Root& root) {
  auto dial = root.template get<"dial">();
  first_result = 0;
  check(crui::spawn(turn_or_sleep(dial), dial));
  check(knob.turn(crui::counter{7}));
  app.step();
  check(first_result == 7);
}

// A full queue adds a turn to its newest sample, and refuses a press it cannot keep.
template <class Root>
void a_full_queue(crui::application& app, crui::display& display, Root& root) {
  crui::encoder<2> small{display};
  show(root.template get<"ring">());
  volume.set(crui::counter{0});
  check(small.turn(crui::counter{1}) && small.turn(crui::counter{1}));
  check(small.turn(crui::counter{2}));   // added to the turn before
  check(!small.press());                 // no room, and nothing to add it to
  app.step();
  check(volume.get().value == 20);       // 1 + (1 + 2) steps reached the ring
  check(small.press() && small.release());
  app.step();
  hide(root.template get<"ring">());
}

// What a platform object keeps: the feed turns and presses as the encoder does.
template <class Root>
void a_feed_is_the_encoder(crui::application& app, crui::encoder<>& knob, Root& root) {
  crui::encoder_feed none;
  check(!none);
  crui::encoder_feed wheel = knob.handle();
  check(static_cast<bool>(wheel));
  lv_group_focus_obj(root.template get<"first">().raw());
  clicks = 0;
  check(wheel.press() && wheel.release());
  app.step();
  check(clicks == 1);
  check(wheel.turn(crui::counter{1}));
  app.step();
  check(focused() == root.template get<"second">().raw());
}

// A platform object that feeds an encoder, as a window does with its wheel.
struct wheel_of_a_window {
  crui::encoder_feed feed{};
  int detached = 0;
  void attach(crui::encoder_feed f) { feed = f; }
  void detach(crui::encoder_feed f) {
    if (feed == f) feed = {}, ++detached;
  }
};
static_assert(crui::encoder_feeder<wheel_of_a_window> && !crui::encoder_feeder<int>);
static_assert(std::is_same_v<decltype(crui::encoder{std::declval<crui::display&>(), std::declval<wheel_of_a_window&>()}),
                             crui::encoder<8>>);

// An encoder made with a platform object gives it its feed, and takes it back when it ends.
template <class Root>
void a_window_feeds_an_encoder(crui::application& app, crui::display& display, Root& root) {
  wheel_of_a_window window;
  {
    crui::encoder wheel{display, window};
    check(static_cast<bool>(window.feed));
    lv_group_focus_obj(root.template get<"first">().raw());
    check(window.feed.turn(crui::counter{1}));
    app.step();
    check(focused() == root.template get<"second">().raw());
  }
  check(!window.feed && window.detached == 1);
}

// A button that is hidden while it has the focus gets no press: the next one in sight does, and with none in
// sight nobody, also when one appears before the button is let go.
int presses_of_first = 0, presses_of_second = 0;
constinit crui::state first_hidden{false};
constinit crui::state second_hidden{false};
constexpr auto two_buttons = crui::column(
    crui::button({.ext_click_area = 24, .hidden = crui::bind(first_hidden), .on_clicked = [] { ++presses_of_first; }}),
    crui::group({.hidden = crui::bind(second_hidden)}, crui::button({.ext_click_area = 24, .on_clicked = [] { ++presses_of_second; }})));

void a_press_goes_to_what_is_seen(crui::application& app, crui::encoder<>& knob, crui::display& display) {
  const auto press = [&] {
    check(knob.press());
    app.advance(40 * ms), app.step();
  };
  const auto release = [&] {
    check(knob.release());
    app.advance(40 * ms), app.step();
  };
  auto root = crui::mount<two_buttons>(display.screen());
  check(root.has_value());
  press(), release();
  check(presses_of_first == 1 && presses_of_second == 0);
  first_hidden = true;
  press(), release();
  check(presses_of_first == 1 && presses_of_second == 1);
  second_hidden = true;  // its parent is hidden, not the button itself
  press();
  first_hidden = false;
  release();
  check(presses_of_first == 1 && presses_of_second == 1);
  press(), release();
  check(presses_of_first == 2 && presses_of_second == 1);
}

// A button built inside a hidden widget, the first of the focus order, leaves the order with no focus. A turn
// gives one, at the start or at the end of what can be seen, and counts it as its first step. A turn while the
// button of the encoder is down is dropped, as LVGL drops it, and gives none.
constexpr auto hidden_first = crui::column(
    crui::group({.hidden = true}, crui::button({.size = {100 * px, 48 * px}})),
    crui::button({.id = "one", .size = {100 * px, 48 * px}}), crui::button({.id = "two", .size = {100 * px, 48 * px}}),
    crui::button({.id = "three", .size = {100 * px, 48 * px}}));

void a_turn_finds_the_focus(crui::application& app, crui::encoder<>& knob, crui::display& display) {
  const auto turned_to = [&](int steps) {
    auto root = crui::mount<hidden_first>(display.screen());
    check(root.has_value());
    check(knob.turn(crui::counter{steps}));
    app.step();
    const lv_obj_t* now = focused();
    if (now == root->get<"one">().raw()) return 1;
    if (now == root->get<"two">().raw()) return 2;
    return now == root->get<"three">().raw() ? 3 : 0;
  };
  check(turned_to(1) == 1);
  check(turned_to(2) == 2);
  check(turned_to(-1) == 3);
  check(turned_to(-2) == 2);

  auto before = crui::mount<two_buttons>(display.screen());
  check(before.has_value());
  check(knob.press());
  app.advance(40 * ms), app.step();
  before.unmount();
  auto root = crui::mount<hidden_first>(display.screen());
  check(root.has_value());
  check(knob.turn(crui::counter{1}));
  app.step();
  check(focused() == nullptr);
  check(knob.release());
  app.advance(40 * ms), app.step();
}

// LVGL keeps the device, its read timer and the focus order on its heap; CppReflectUI nothing.
void costs_what_lvgl_takes(crui::application& app, crui::display& display) {
  const auto before = app.heap();
  {
    crui::encoder second{display};
    const auto with = app.heap();
    check(second.raw() != nullptr && with.used > before.used);
    std::printf("an encoder: %zu bytes of LVGL's heap\n", with.used - before.used);
  }
  check(app.heap().used == before.used);
}

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  //! [declare]
  crui::encoder knob{display};  // before the widgets: they join its focus order as they are made
  auto root = crui::mount<ui>(display.screen());
  //! [declare]
  if (!root) return 1;
  app.advance(40 * ms), app.step();  // the layout: the widgets get their places
  hide(root->get<"ring">());

  a_turn_moves_the_focus(app, knob, *root);
  a_press_clicks_the_focused_button(app, knob, *root);
  a_press_edits_a_slider(app, knob, *root);
  a_widget_takes_the_turns(app, knob, *root);
  a_task_waits_for_a_turn(app, knob, *root);
  a_turn_is_an_arm_of_first(app, knob, *root);
  a_full_queue(app, display, *root);
  a_feed_is_the_encoder(app, knob, *root);
  a_window_feeds_an_encoder(app, display, *root);
  costs_what_lvgl_takes(app, display);
  a_handler_set_at_run_time(app, knob, *root);  // last: the button keeps the handler and the turns
  root.unmount();
  a_leaving_page_takes_no_turn(app, knob, display);
  a_press_goes_to_what_is_seen(app, knob, display);
  a_turn_finds_the_focus(app, knob, display);

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
