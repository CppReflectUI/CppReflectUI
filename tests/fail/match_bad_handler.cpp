#include <crui/crui.hpp>
enum class mode { off, eco, sport };
int f(mode m) { return crui::match(m)(crui::otherwise.then([](const char*) { return 0; })); }
