#include <lv/lv.hpp>
#include <lv/pointer.hpp>
constinit lv::frame<32, 32> frame;
lv::pointer_sample asked() { return {}; }
void run(lv::application& app) { lv::pointer<0> touch{lv::display{app, frame}, &asked}; }
