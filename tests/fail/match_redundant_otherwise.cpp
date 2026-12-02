#include <crui/crui.hpp>
enum class mode { off, eco, sport };
int f(mode m) { return crui::match(m)(crui::is<mode::off, mode::eco, mode::sport>.then([] { return 0; }), crui::otherwise.then([] { return 1; })); }
