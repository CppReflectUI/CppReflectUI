#include <crui/crui.hpp>
using namespace crui::units;
constexpr auto early = crui::style({.radius = crui::raw(8 * px)});  // reads the settings
template <>
inline constexpr crui::config crui::cfg<crui::override>{.rules = {.raw_style_values = true}};
