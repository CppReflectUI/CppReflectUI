// CppReflectUI compiles with LVGL's flex left out (LV_USE_FLEX 0, set for this file in tests/CMakeLists.txt): a tree,
// a style, a look-free screen and a run-time set build; only crui::row and crui::column need flex
// (tests/fail/no_flex_row.cpp).
#include <crui/crui.hpp>

namespace {

using namespace crui::units;

constexpr auto ui = crui::group({.size = {100 * px, 40 * px}}, crui::label({.id = "text", .text = "no flex"}),
                              crui::button({.id = "go", .ext_click_area = 24, .x = 50 * px}));

}  // namespace

int build(crui::obj parent) {
  auto root = crui::mount<ui>(parent);
  if (!root) return 1;
  root->get<"text">().set({.text = "still no flex"});
  return 0;
}

int main() { return 0; }  // compiling is the test: the LVGL linked here has flex
