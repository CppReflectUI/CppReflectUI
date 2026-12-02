#include <crui/crui.hpp>
enum class mode { off, eco, sport };
int f(int n) { return crui::match(n)(crui::otherwise.then([] { return 0; }), crui::is<2>.then([] { return 1; })); }
