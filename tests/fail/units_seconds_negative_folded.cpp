#include <crui/crui.hpp>
struct pause { crui::duration d; };
constexpr pause p{-1 * crui::sec};
