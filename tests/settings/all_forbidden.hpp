// The five restrictions at once, for tests/settings_zero_cost.cpp.
#include <crui/config.hpp>

template <>
inline constexpr crui::config crui::cfg<crui::override>{
    .allow = {.allocation = false, .threads = false, .files = false, .floating_point = false, .shadowed_tokens = false}};
