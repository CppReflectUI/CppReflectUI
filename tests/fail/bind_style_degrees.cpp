// A style value in tenths of a degree does not follow a state of whole degrees.
#include <crui/crui.hpp>

constinit crui::state turn{90 * crui::deg};
constexpr auto ui = crui::group({.style = crui::style({.transform_rotation = crui::bind(turn)})});

int main() {}
