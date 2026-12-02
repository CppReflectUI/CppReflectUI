#include <crui/crui.hpp>
#include <crui/pointer.hpp>
constinit crui::frame<32, 32> frame;
crui::pointer_sample asked() { return {}; }
void run(crui::application& app) { crui::pointer<0> touch{crui::display{app, frame}, &asked}; }
