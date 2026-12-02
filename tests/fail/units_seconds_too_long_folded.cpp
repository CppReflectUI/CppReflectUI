#include <crui/crui.hpp>
struct pause { crui::duration d; };
constexpr pause p{2'000'001 * crui::sec};
