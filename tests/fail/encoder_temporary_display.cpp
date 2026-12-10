// An encoder keeps a pointer to its display, so a temporary display is refused.
#include <crui/crui.hpp>
#include <crui/encoder.hpp>

crui::display make();
void f() { crui::encoder knob{make()}; }
