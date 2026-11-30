// A part of CppReflectUI that needs allocation, in a project that does not allow it.
#include <lv/config.hpp>

template <>
inline constexpr lv::config lv::cfg<lv::override>{.allow = {.allocation = false}};

#include <lv/lv.hpp>
#include <lv/ui_scheduler.hpp>

void use() {
  lv::ui_scheduler ui;
  ui.post([] {});
}
