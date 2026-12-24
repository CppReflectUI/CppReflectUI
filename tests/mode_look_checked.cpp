// A mode look with a checked layer on two buttons whose checked state follows computeds of the state that the
// display follows: after the switch, each button shows the layer of its own state, background and text, in the
// new mode (the segments of the coffee machine's service page).
#include <crui/computed.hpp>
#include <crui/crui.hpp>
#include <crui/mode_look.hpp>
#include <crui/signal.hpp>
#include <crui/signal_motion.hpp>

#include "check.hpp"

#include <cstdint>
#include <cstdio>

// The themes of this test's displays, which the check of the text reads.
template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::day, crui::signal::dark>;

namespace {

using namespace crui::units;

constexpr char day_json[] = {
#embed "mode_checked_day.json"
    , 0};
constexpr char dark_json[] = {
#embed "mode_checked_dark.json"
    , 0};
constexpr auto day_tokens = crui::tokens<day_json>;
constexpr auto dark_tokens = crui::tokens<dark_json>;

struct day_design {};
struct dark_design {};

}  // namespace

template <>
inline constexpr crui::design_of<decltype(day_tokens)> crui::design<day_design>{.tokens = day_tokens};
template <>
inline constexpr crui::design_of<decltype(dark_tokens)> crui::design<dark_design>{.tokens = dark_tokens};
template <>
inline constexpr crui::mode_designs_of<day_design, dark_design> crui::mode_designs<crui::override>{};

namespace {

using crui::signal::mode;
constinit crui::state<mode> current{mode::day};

template <mode M>
constinit crui::computed in_mode{[](mode m) { return m == M; }, current};

template <mode M>
constexpr auto segment(const char* id) {
  return crui::button({.id = id, .checked = crui::bind(in_mode<M>), .ext_click_area = 24, .look = crui::mode_look<"choice">, .on_clicked = [] { current = M; }},
                    crui::label({.text = id, .style = crui::contrast_unchecked<"the colors only tell the modes apart">}));
}

constexpr auto ui = crui::row({.size = {200 * px, 60 * px}}, segment<mode::day>("day"), segment<mode::dark>("dark"));

constinit crui::frame<200, 60> frame;

constexpr lv_color_t rgb(std::uint32_t h) {
  return {.blue = static_cast<std::uint8_t>(h), .green = static_cast<std::uint8_t>(h >> 8), .red = static_cast<std::uint8_t>(h >> 16)};
}
bool same(lv_color_t a, lv_color_t b) { return a.red == b.red && a.green == b.green && a.blue == b.blue; }

struct look {
  lv_color_t bg;
  lv_opa_t bg_opa;
  lv_color_t text;
};

look shown(lv_obj_t* o) {
  return {lv_obj_get_style_bg_color(o, LV_PART_MAIN), lv_obj_get_style_bg_opa(o, LV_PART_MAIN),
          lv_obj_get_style_text_color(lv_obj_get_child(o, 0), LV_PART_MAIN)};
}

bool is_checked_look(lv_obj_t* o, lv_color_t active, lv_color_t on_active) {
  const look l = shown(o);
  return lv_obj_has_state(o, LV_STATE_CHECKED) && same(l.bg, active) && l.bg_opa == LV_OPA_COVER && same(l.text, on_active);
}

bool is_plain_look(lv_obj_t* o, lv_color_t reading) {
  const look l = shown(o);
  return !lv_obj_has_state(o, LV_STATE_CHECKED) && l.bg_opa == LV_OPA_TRANSP && same(l.text, reading);
}

// Half way through a change, both the background and the text are between their two ends: neither moves alone.
bool both_on_the_way(lv_obj_t* o, look from, look to) {
  const look l = shown(o);
  const bool bg_moving = l.bg_opa != from.bg_opa && l.bg_opa != to.bg_opa;
  const bool text_moving = !same(l.text, from.text) && !same(l.text, to.text);
  return bg_moving && text_moving;
}

// Signal moves a button's background and text to a new state together, in its press time.
constexpr int press_ms = static_cast<int>(crui::signal::motion.duration.press->raw());
constexpr int tick_ms = 10;
constexpr int done_ms = press_ms + tick_ms;

void wait(int ms) {
  for (int i = 0; i < ms / tick_ms; ++i) {
    lv_tick_inc(tick_ms);
    lv_timer_handler();
  }
}

void tap(lv_obj_t* o) {
  lv_obj_send_event(o, LV_EVENT_PRESSED, nullptr);
  lv_obj_send_event(o, LV_EVENT_RELEASED, nullptr);
  lv_obj_send_event(o, LV_EVENT_CLICKED, nullptr);
}

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame, crui::signal::day};
  display.follow(current, {crui::signal::day, crui::signal::dark});
  auto w = crui::mount<ui>(display.screen());
  check(w.has_value());
  if (!w) return 1;
  lv_obj_t* day = w->get<"day">().raw();
  lv_obj_t* dark = w->get<"dark">().raw();
  wait(done_ms);
  check(is_checked_look(day, rgb(0xd98a3d), rgb(0xffffff)));
  check(is_plain_look(dark, rgb(0x202020)));
  const look dark_before = shown(dark), day_before = shown(day);

  // The state changes in code: dark is checked at once, and both segments move their background and text
  // together, ending in the dark mode's layers after Signal's press time.
  current = mode::dark;
  check(lv_obj_has_state(dark, LV_STATE_CHECKED) && !lv_obj_has_state(day, LV_STATE_CHECKED));
  wait(press_ms / 2);
  check(both_on_the_way(dark, dark_before, {rgb(0xe0a050), LV_OPA_COVER, rgb(0x101010)}));
  check(both_on_the_way(day, day_before, {rgb(0xd4ff3a), LV_OPA_TRANSP, rgb(0xf0f0f0)}));
  wait(done_ms);
  check(is_checked_look(dark, rgb(0xe0a050), rgb(0x101010)));
  check(is_plain_look(day, rgb(0xf0f0f0)));

  // And back, by a tap on a segment, as the user does it.
  tap(day);
  wait(done_ms);
  check(is_checked_look(day, rgb(0xd98a3d), rgb(0xffffff)));
  check(is_plain_look(dark, rgb(0x202020)));
  tap(dark);
  wait(done_ms);
  check(is_checked_look(dark, rgb(0xe0a050), rgb(0x101010)));
  check(is_plain_look(day, rgb(0xf0f0f0)));

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
