// crui::animate on a part or a state, with a precondition broken. Each case is run by a ctest that expects the program
// to stop (animate_style_violation_*): they are a file of their own, so that tests/animate_style.cpp, which the
// nightly compile cost measures as the probe animate_style, stays what it measures.
#include <crui/animate.hpp>
#include <crui/crui.hpp>

#include <cstdint>
#include <cstdio>
#include <string_view>

namespace {

using namespace crui::units;

// A named number wider than LVGL's number of an animation.
struct total {
  std::uint64_t value;
};

// The case comes from the command line, so that the compiler cannot fold the call.
int broken(std::string_view which, int argc) {
  crui::view<"arc"> arc{lv_arc_create(lv_screen_active())};
  const double far = argc * 2.0;  // 4: past the end of a curve's x
  if (which == "in_no_widget")
    static_cast<void>(crui::animate(crui::in<"knob">(crui::view<"arc">{nullptr}), {.opa = {0 * pct, 100 * pct}}, 100 * ms));
  if (which == "in_no_property") static_cast<void>(crui::animate(crui::in<"knob">(arc), {}, 100 * ms));
  if (which == "in_two_properties")
    static_cast<void>(crui::animate(crui::in<"knob">(arc), {.opa = {0 * pct, 100 * pct}, .translate_x = {0 * px, 5 * px}}, 100 * ms));
  if (which == "in_too_long")
    static_cast<void>(crui::animate(crui::in<"knob">(arc), {.opa = {0 * pct, 100 * pct}}, crui::duration{std::uint32_t{1} << (argc * 15 + 1)}));
  if (which == "in_unusable_curve")
    static_cast<void>(crui::animate(crui::in<"knob">(arc), {.opa = {0 * pct, 100 * pct}}, 100 * ms, crui::bezier{far, 0, 0.5, 1}));
  // A state: its end in another scale than it stands in, too long a time, a curve LVGL cannot follow,
  // an end that LVGL's number of 32 bits with a sign does not hold.
  static constinit crui::state pan{0 * px};
  if (which == "state_mixed_scales") static_cast<void>(crui::animate(pan, argc * 25 * pct, 100 * ms));
  if (which == "state_too_long")
    static_cast<void>(crui::animate(pan, 10 * px, crui::duration{std::uint32_t{1} << (argc * 15 + 1)}));
  if (which == "state_unusable_curve")
    static_cast<void>(crui::animate(pan, 10 * px, 100 * ms, crui::bezier{far, 0, 0.5, 1}));
  static constinit crui::state<total> sum{total{0}};
  if (which == "state_end_too_large") static_cast<void>(crui::animate(sum, total{std::uint64_t{1} << (argc * 16)}, 100 * ms));
  // LVGL's paths cannot work out the values of so long a way.
  static constinit crui::state count{crui::counter{0}};
  if (which == "state_way_too_long") static_cast<void>(crui::animate(count, crui::counter{argc * 2'000'000}, 100 * ms));
  std::printf("no contract violation\n");
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  lv_init();
  lv_test_display_create(320, 240);
  return broken(argc == 2 ? argv[1] : "", argc);
}
