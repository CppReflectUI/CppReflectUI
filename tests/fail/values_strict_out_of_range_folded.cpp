#include <crui/crui.hpp>
static_assert(crui::strict<int>{5'000'000'000}.raw() != 0);
