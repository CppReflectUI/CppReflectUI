#include <lv/lv.hpp>
#include <lv/pointer.hpp>
// A platform object that only detaches is no feeder: the pointer takes it as the function of a polled one.
struct half {
  void detach(lv::pointer_feed) {}
};
void run(lv::display& d, half& h) { lv::pointer mouse{d, h}; }
