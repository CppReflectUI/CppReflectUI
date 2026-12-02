// A part of CppReflectUI that needs files, in a project that does not allow it.
#include <crui/config.hpp>

template <>
inline constexpr crui::config crui::cfg<crui::override>{.allow = {.files = false}};

#include <crui/crui.hpp>
#include <crui/png.hpp>

void use() {
  static_cast<void>(crui::write_png(crui::screen_active(), "screen.png"));
}
