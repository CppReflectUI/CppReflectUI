#include <crui/crui.hpp>
#include <crui/pointer.hpp>
constinit crui::frame<320, 240> frame;
crui::pointer_sample asked() { return {}; }
void run(crui::display& d, int n) { crui::pointer panel{d, [n] { return crui::pointer_sample{{n, n}, crui::pressed}; }}; }
