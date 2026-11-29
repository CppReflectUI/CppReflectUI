// lv::row with LVGL built without flex (LV_USE_FLEX 0, set for this file in tests/CMakeLists.txt).
#include <lv/lv.hpp>

constexpr auto ui = lv::row(lv::label({.text = "a"}));
int build(lv::obj parent) { return lv::mount<ui>(parent).has_value() ? 0 : 1; }
