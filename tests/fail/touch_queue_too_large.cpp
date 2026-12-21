#include <crui/crui.hpp>
#include <crui/touch.hpp>
void run(crui::display& d) { crui::touch<1000> panel{d}; }
