// A part of CppReflectUI that needs allocation, in a project that does not allow it.
#include <crui/config.hpp>

template <>
inline constexpr crui::config crui::cfg<crui::override>{.allow = {.allocation = false}};

#include <crui/crui.hpp>
#include <crui/png.hpp>

void use() {
  static_cast<void>(crui::encode_png(crui::screen_active()));
}
