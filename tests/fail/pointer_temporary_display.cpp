#include <crui/crui.hpp>
#include <crui/pointer.hpp>
constinit crui::frame<320, 240> frame;
crui::pointer_sample asked() { return {}; }
void run(crui::application& app) { crui::pointer mouse{crui::display{app, frame}}; }
