// What follows the function of crui::painted is a state, not a value.
#include <crui/crui.hpp>
#include <crui/painted.hpp>

constexpr int number = 3;
void draw(crui::painted_line&, int) {}
constexpr auto ui = crui::group(crui::painted(&draw, number));
