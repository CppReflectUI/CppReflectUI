#include <crui/crui.hpp>
crui::task<> f() { co_await crui::first(crui::sleep(1 * crui::sec).then([](int) {})); }
