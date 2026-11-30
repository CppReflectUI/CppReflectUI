// CppReflectUI compiles with LVGL's flex left out (LV_USE_FLEX 0, set for this file in tests/CMakeLists.txt): a tree,
// a style, a look-free screen and a run-time set build; only lv::row and lv::column need flex
// (tests/fail/no_flex_row.cpp).
#include <lv/lv.hpp>

namespace {

using namespace lv::units;

constexpr auto ui = lv::group({.size = {100 * px, 40 * px}}, lv::label({.id = "text", .text = "no flex"}),
                              lv::button({.id = "go", .x = 50 * px}));

}  // namespace

int build(lv::obj parent) {
  auto root = lv::mount<ui>(parent);
  if (!root) return 1;
  root->get<"text">().set({.text = "still no flex"});
  return 0;
}

int main() { return 0; }  // compiling is the test: the LVGL linked here has flex
