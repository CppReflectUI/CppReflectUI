// lv::mode_look at its edges: a look mounted before any display follows a state takes the first design, and a
// state with more values than there are designs takes the last design for the values past them.
#include <lv/lv.hpp>
#include <lv/mode_look.hpp>

#include "check.hpp"

#include <cstdint>
#include <cstdio>

namespace {

using namespace lv::units;

constexpr char day_json[] = {
#embed "mode_day.json"
    , 0};
constexpr char dark_json[] = {
#embed "mode_dark.json"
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

// Four values and two designs.
enum class light { dawn, noon, dusk, night };
constinit lv::state<light> now{light::dawn};

constexpr auto tile = lv::box({.size = {40 * px, 40 * px}, .look = lv::mode_look<"tile">});

constinit lv::frame<80, 80> frame;

constexpr lv_color_t rgb(std::uint32_t h) {
  return {.blue = static_cast<std::uint8_t>(h), .green = static_cast<std::uint8_t>(h >> 8), .red = static_cast<std::uint8_t>(h >> 16)};
}
constexpr lv_color_t day_card = rgb(0xffffff);
constexpr lv_color_t dark_card = rgb(0x2a221d);

bool shows(lv_obj_t* o, lv_color_t c) {
  const lv_color_t bg = lv_obj_get_style_bg_color(o, LV_PART_MAIN);
  return bg.red == c.red && bg.green == c.green && bg.blue == c.blue;
}

}  // namespace

int main() {
  lv::application app;
  lv::display display{app, frame};

  // No display follows a state yet: the first design.
  auto first = lv::mount<tile>(display.screen());
  check(first.has_value());
  if (!first) return 1;
  check(shows(first->root().raw(), day_card));

  display.follow(now, {lv::theme_styles{}, lv::theme_styles{}, lv::theme_styles{}, lv::theme_styles{}});
  now = light::noon;
  check(shows(first->root().raw(), dark_card));

  // Past the designs: the last design, for a look that is switched and for one mounted then.
  now = light::night;
  check(shows(first->root().raw(), dark_card));
  auto later = lv::mount<tile>(display.screen());
  check(later.has_value());
  if (later) check(shows(later->root().raw(), dark_card));
  now = light::dawn;
  check(shows(first->root().raw(), day_card));
  if (later) check(shows(later->root().raw(), day_card));

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
