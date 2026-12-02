// A program whose settings come from tests/settings/project.json, through cppreflectui_settings().
#include <crui/crui.hpp>

#include "check.hpp"

static_assert(!crui::detail::project<crui::override>.allow.threads);
static_assert(crui::detail::project<crui::override>.rules.raw_style_values);
static_assert(crui::detail::project<crui::override>.limits.compile_time_image.value == 64);

using namespace crui::units;

int settings_library_answer();

constexpr auto ui = crui::box({.id = "card", .style = {.radius = 8 * px}});  // rules.raw_style_values

int main() {
  lv_init();
  lv_test_display_create(320, 240);
  auto root = crui::mount<ui>(crui::screen_active());
  check(root.has_value());
  check(settings_library_answer() == 42);
  check(lv_obj_get_style_radius(root->get<"card">().raw(), LV_PART_MAIN) == 8);
  root.unmount();
  lv_deinit();
  return failures;
}
