#include <crui/crui.hpp>
crui::frame<320, 240> frame;
void f(crui::application& app) { crui::display display{app, frame, [](crui::area) {}}; }
