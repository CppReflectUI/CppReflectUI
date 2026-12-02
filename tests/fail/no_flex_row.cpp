// crui::row with LVGL built without flex (LV_USE_FLEX 0, set for this file in tests/CMakeLists.txt).
#include <crui/crui.hpp>

constexpr auto ui = crui::row(crui::label({.text = "a"}));
int build(crui::obj parent) { return crui::mount<ui>(parent).has_value() ? 0 : 1; }
