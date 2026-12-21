#include <crui/crui.hpp>
#include <crui/touch.hpp>
constinit crui::frame<320, 240> frame;
void run(crui::application& app) { crui::touch panel{crui::display{app, frame}}; }
