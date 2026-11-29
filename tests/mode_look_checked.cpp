// A mode look with a checked layer on two buttons whose checked state follows computeds of the state that the
// display follows: after the switch, each button shows the layer of its own state, background and text, in the
// new mode (the segments of the coffee machine's service page).
#include <lv/computed.hpp>
#include <lv/lv.hpp>
#include <lv/mode_look.hpp>
#include <lv/signal.hpp>

#include "check.hpp"

#include <cstdint>
#include <cstdio>

namespace {

using namespace lv::units;

constexpr char day_json[] = {
#embed "mode_checked_day.json"
    , 0};
constexpr char dark_json[] = {
#embed "mode_checked_dark.json"
    , 0};
constexpr auto day_tokens = lv::tokens<day_json>;
constexpr auto dark_tokens = lv::tokens<dark_json>;

struct day_design {};
struct dark_design {};

}  // namespace

template <>
inline constexpr lv::design_of<decltype(day_tokens)> lv::design<day_design>{.tokens = day_tokens};
template <>
inline constexpr lv::design_of<decltype(dark_tokens)> lv::design<dark_design>{.tokens = dark_tokens};
template <>
inline constexpr lv::mode_designs_of<day_design, dark_design> lv::mode_designs<lv::override>{};

namespace {

using lv::signal::mode;
constinit lv::state<mode> current{mode::day};

template <mode M>
constinit lv::computed in_mode{[](mode m) { return m == M; }, current};

template <mode M>
constexpr auto segment(const char* id) {
  return lv::button({.id = id, .checked = lv::bind(in_mode<M>), .look = lv::mode_look<"choice">, .on_clicked = [] { current = M; }},
                    lv::label({.text = id}));
}

constexpr auto ui = lv::row({.size = {200 * px, 60 * px}}, segment<mode::day>("day"), segment<mode::dark>("dark"));

constinit lv::frame<200, 60> frame;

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

// Time for the transitions of LVGL's theme to end: a button's background follows its state 70 ms late and over
// 80 ms more, its text at once.
void wait(int ms) {
  for (int i = 0; i < ms / 10; ++i) {
    lv_tick_inc(10);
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
  lv::application app;
  lv::display display{app, frame, lv::signal::day};
  display.follow(current, {lv::signal::day, lv::signal::dark});
  auto w = lv::mount<ui>(display.screen());
  check(w.has_value());
  if (!w) return 1;
  lv_obj_t* day = w->get<"day">().raw();
  lv_obj_t* dark = w->get<"dark">().raw();
  wait(500);
  check(is_checked_look(day, rgb(0xd98a3d), rgb(0xffffff)));
  check(is_plain_look(dark, rgb(0x202020)));

  // The state changes in code: dark is checked and shows the dark mode's checked layer.
  current = mode::dark;
  check(lv_obj_has_state(dark, LV_STATE_CHECKED) && !lv_obj_has_state(day, LV_STATE_CHECKED));  // at once
  check(same(shown(dark).text, rgb(0x101010)));  // the text at once; the background after the theme's transition
  wait(500);
  check(is_checked_look(dark, rgb(0xe0a050), rgb(0x101010)));
  check(is_plain_look(day, rgb(0xf0f0f0)));

  // And back, by a tap on a segment, as the user does it.
  tap(day);
  wait(500);
  check(is_checked_look(day, rgb(0xd98a3d), rgb(0xffffff)));
  check(is_plain_look(dark, rgb(0x202020)));
  tap(dark);
  wait(500);
  check(is_checked_look(dark, rgb(0xe0a050), rgb(0x101010)));
  check(is_plain_look(day, rgb(0xf0f0f0)));

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
