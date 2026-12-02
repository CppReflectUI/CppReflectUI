// crui/crui.hpp alone: the error names the header of the name (crui/detail/missing.hpp).
#include <crui/crui.hpp>

constexpr auto a = crui::label();
constexpr auto b = crui::button();
crui::one_of<a, b> slot;
