// lv/lv.hpp alone: the error names the header of the name (lv/detail/missing.hpp).
#include <lv/lv.hpp>

lv::task<> wait(lv::obj page) {
  co_await lv::swiped<lv::swipe::left>(page);
}
