#include <crui/crui.hpp>
crui::task<> f(crui::view<"label"> label) {
  co_await crui::animate(label, {.text = {0, 1}}, 100 * crui::ms);
}
