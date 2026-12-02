#include <crui/crui.hpp>
enum class mode { off, eco, sport };
int f(mode m) { return crui::match(m)(42); }
