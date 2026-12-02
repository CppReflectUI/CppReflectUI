#include <crui/crui.hpp>
crui::task<> f(crui::view<"button"> b) {
  co_await crui::first(b.next().clicked.then([] {}), crui::sleep(5 * crui::sec));
}
