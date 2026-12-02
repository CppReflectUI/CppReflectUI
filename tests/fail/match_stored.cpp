#include <crui/crui.hpp>
enum class mode { off, eco, sport };
int f(mode m) { auto later = crui::match(m); return later(crui::otherwise.then([] { return 0; })); }
