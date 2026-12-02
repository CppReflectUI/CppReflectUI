#include <crui/crui.hpp>
crui::task<> f(crui::view<"arc"> arc) {
  co_await crui::first(crui::animate(arc, {.value = {0, 100}}, 100 * crui::ms).then([](int*) {}));
}
