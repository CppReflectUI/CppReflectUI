// crui/crui.hpp alone: the error names the header of the name (crui/detail/missing.hpp).
#include <crui/crui.hpp>

constinit crui::state<crui::counter> number{crui::counter{0}};
void draw(int&, crui::counter) {}
constexpr auto ui = crui::group(crui::painted(&draw, number));
