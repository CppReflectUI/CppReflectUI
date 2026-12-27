// The picture of a frame, which needs files, in a project that does not allow it.
#include <crui/config.hpp>

template <>
inline constexpr crui::config crui::cfg<crui::override>{.allow = {.files = false}};

#include <crui/crui.hpp>
#include <crui/png.hpp>

constinit crui::frame<8, 8> shown;

void use() {
  static_cast<void>(crui::write_png(shown, "shown.png"));
}
