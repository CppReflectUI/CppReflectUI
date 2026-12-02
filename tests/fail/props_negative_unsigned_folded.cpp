#include <crui/crui.hpp>
// The same mistake inside a larger expression, which GCC folds: see crui/detail/checked.hpp.
struct sweep { crui::nonnegative<crui::angle> a; };
constexpr sweep s{-1 * crui::deg};
