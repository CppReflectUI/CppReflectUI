#include <crui/crui.hpp>
crui::task<> f(crui::view<"arc"> arc) { co_await crui::animate(arc, {.value = {100}}, 100 * crui::ms); }
