#include <crui/crui.hpp>
crui::task<> f(crui::obj box) { co_await crui::animate(box, {.width = {0, 100}}, 100 * crui::ms); }
