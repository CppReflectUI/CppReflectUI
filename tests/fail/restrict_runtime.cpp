// A part of CppReflectUI that needs floating point, in a project that does not allow it.
#include <crui/config.hpp>
#include <crui/runtime.hpp>

template <>
inline constexpr crui::config crui::cfg<crui::override>{.allow = {.floating_point = false}};

#include <crui/crui.hpp>

void use() {
  static_cast<void>(crui::runtime<"obj", "label">::load("{}", crui::screen_active()));
}
