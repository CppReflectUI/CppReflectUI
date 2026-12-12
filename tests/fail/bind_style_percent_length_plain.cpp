// Allowing plain style values does not turn a percentage into a length in a binding.
#include <crui/crui.hpp>

template <>
inline constexpr crui::config crui::cfg<crui::override>{.rules = {.raw_style_values = true}};

constinit crui::state half{crui::percent{50}};
constexpr auto ui = crui::group({.style = crui::style({.translate_x = crui::bind(half)})});

int main() {}
