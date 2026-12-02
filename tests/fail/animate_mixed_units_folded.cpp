#include <crui/crui.hpp>
// The same mistake inside a larger expression, which GCC folds: see crui/detail/checked.hpp.
constexpr crui::animatable<"obj"> what{.width = {10 * crui::px, 50 * crui::pct}};
