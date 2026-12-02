#include <crui/crui.hpp>
int f(int n) { return crui::match(n)(crui::otherwise.then([] { return 0; }), crui::otherwise.then([] { return 1; })); }
