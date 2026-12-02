// crui/crui.hpp alone: the error names the header of the name (crui/detail/missing.hpp).
#include <crui/crui.hpp>

constexpr int items[] = {1, 2};
constexpr auto parts = crui::for_each<items>([]<int I> { return crui::label(); });
