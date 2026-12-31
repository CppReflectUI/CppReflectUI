#include "user.hpp"

#include <crui/crui.hpp>
#include <crui/scenario.hpp>
#include <crui/signal.hpp>

#include <string_view>

namespace coffee {
namespace {

// The side of a button, from Signal's tokens.
constexpr int button_side = sig.size.target->raw();

// The moves of a finger on its way: enough reads for LVGL to know a swipe.
constexpr int moves = 6;

// Where a widget stands on the screen; nowhere, when the screen has no such widget.
crui::area place_of(crui::obj widget) { return widget ? crui::area_of(widget) : crui::area{}; }

// The first square button that a press reaches on the way from `at`, `by` at a time.
crui::point first_button(const stage& user, crui::point at, crui::point by) {
  for (int i = 0; i < button_side; ++i, at = {at.x + by.x, at.y + by.y}) {
    const crui::area found = place_of(crui::widget_at(user.display, at));
    if (found.width == button_side && found.height == button_side) return crui::middle(found);
  }
  return {};
}

}  // namespace

crui::point middle_of(const stage& user, std::string_view text) {
  return crui::middle(place_of(crui::widget_with_text(user.display, text)));
}

crui::point left_of(const stage& user, std::string_view text) {
  const crui::area label = place_of(crui::widget_with_text(user.display, text));
  return {label.x - sig.space._2->raw(), label.y + label.height / 2};
}

bool reads(const stage& user, std::string_view text) {
  return static_cast<bool>(crui::widget_with_text(user.display, text));
}

crui::point button_under(const stage& user, std::string_view text, bool from_right) {
  const crui::area label = place_of(crui::widget_with_text(user.display, text));
  const int x = from_right ? label.x + label.width - button_side / 2 : label.x + button_side / 2;
  return first_button(user, {x, label.y + label.height}, {0, 1});
}

crui::point button_beside(const stage& user, std::string_view text) {
  return first_button(user, {width - 1, middle_of(user, text).y}, {-1, 0});
}

crui::task<> tap(stage user, crui::point at) {
  co_await crui::tap(user.finger, at);
  co_await crui::sleep(settled);
}

crui::task<> hold(stage user, crui::point at, crui::duration time) {
  co_await crui::press_and_hold(user.finger, at, time);
  co_await crui::sleep(settled);
}

crui::task<> drag(stage user, crui::point from, crui::point by) {
  co_await crui::drag(
    user.finger, {.from = from, .to = {from.x + by.x, from.y + by.y}, .takes = {moves * tick.ms}}
  );
  co_await crui::sleep(settled);
}

}  // namespace coffee
