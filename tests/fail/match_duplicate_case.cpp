#include <crui/crui.hpp>
enum class mode { off, eco, sport };
int f(mode m) { return crui::match(m)(crui::is<mode::off, mode::eco>.then([] { return 0; }), crui::is<mode::eco, mode::sport>.then([] { return 1; })); }
