#include <crui/crui.hpp>
#include <crui/pointer.hpp>
constinit crui::frame<320, 240> frame;
crui::pointer_sample asked() { return {}; }
void run(crui::display& d) { crui::pointer panel{d, &asked}; static_cast<void>(panel.press({1, 2})); }
