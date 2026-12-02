#include <crui/crui.hpp>
struct blob {};
int f(blob b) { return crui::match(b)(crui::otherwise.then([] { return 0; })); }
