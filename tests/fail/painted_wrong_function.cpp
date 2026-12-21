// The painting function takes the value of each state it names, after the line.
#include <crui/crui.hpp>
#include <crui/painted.hpp>

constinit crui::state<crui::counter> number{crui::counter{0}};
void draw(crui::painted_line&) {}
constexpr auto ui = crui::group(crui::painted(&draw, number));
