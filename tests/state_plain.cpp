// The setting that allows plain integer states, for code that has no better name for a number.
#include <crui/list.hpp>
#include <crui/crui.hpp>

#include "check.hpp"

template <>
inline constexpr crui::config crui::cfg<crui::override>{.rules = {.raw_integer_state = true}};

// With the setting, a plain integer names a row too; a number with a fraction still does not.
static_assert(crui::detail::row_key<int> && !crui::detail::row_key<double>);

int main() {
  lv_init();
  lv_test_display_create(320, 240);

  crui::state<int> count{3};
  auto bar = crui::screen_active().add<"bar">().set({.value = crui::bind(count)});
  check(bar.get<"value">() == 3);
  count = 9;
  check(bar.get<"value">() == 9);

  // The setting also allows a computed whose result is a plain integer.
  crui::computed twice{[](int n) { return n * 2; }, count};
  auto other = crui::screen_active().add<"bar">().set({.value = crui::bind(twice)});
  check(twice.get() == 18 && other.get<"value">() == 18);
  count = 21;
  check(other.get<"value">() == 42);

  twice.reset();
  count.reset();
  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
