#include <crui/crui.hpp>
// The same mistake inside a larger expression, which GCC folds: see crui/detail/checked.hpp.
struct pause { crui::duration d; };
constexpr pause p{-1 * crui::ms};
