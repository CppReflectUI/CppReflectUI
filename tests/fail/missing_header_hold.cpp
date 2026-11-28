// lv/lv.hpp alone: the error names the header of the name (lv/detail/missing.hpp).
#include <lv/lv.hpp>

lv::task<> wait(lv::obj ring) {
  co_await lv::hold(ring, lv::duration{1000});
}
