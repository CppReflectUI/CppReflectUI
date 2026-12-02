#include <crui/crui.hpp>
#include <crui/pointer.hpp>
crui::pointer_sample asked() { return {}; }
void run(crui::display& d) {
  crui::pointer touch{d, &asked};
  touch.feed({1, 1}, crui::pressed);
}
