// crui/encoder.hpp, what a program cannot reach through the public names: the steps LVGL takes in one read,
// and which samples a full queue adds together.
// editor-check: skip, the test names the encoder's internals, which the stubs do not declare
#include <crui/crui.hpp>
#include <crui/encoder.hpp>

#include <cstdio>

namespace {

// LVGL's 16 bits of steps for one read.
static_assert(crui::detail::whole_steps(5) == 5 && crui::detail::whole_steps(-5) == -5);
static_assert(crui::detail::whole_steps(40000) == 32767 && crui::detail::whole_steps(-40000) == -32767);
static_assert(crui::detail::whole_steps(32767) == 32767 && crui::detail::whole_steps(-32767) == -32767);

// A turn is added to the sample before when the button did not change, and to no other.
constexpr bool merges() {
  crui::detail::encoder_sample up{2, false};
  if (!crui::detail::merge_turns::merge(up, {3, false}) || up.steps != 5) return false;
  if (crui::detail::merge_turns::merge(up, {1, true}) || up.steps != 5) return false;
  return true;
}
static_assert(merges());

}  // namespace

int main() {
  std::printf("ok\n");
  return 0;
}
