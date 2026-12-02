// A project with a settings file that also specializes crui::cfg: one or the other. The file's
// header, which CMake includes first, defines the specialization, so this one is a second.
#include <crui/crui.hpp>

template <>
inline constexpr crui::config crui::cfg<crui::override>{.rules = {.raw_style_values = true}};
