#include <lv/lv.hpp>
#include <lv/pointer.hpp>
lv::pointer_sample asked() { return {}; }
void run(lv::display& d) {
  lv::pointer touch{d, &asked};
  touch.move({1, 1});
}
