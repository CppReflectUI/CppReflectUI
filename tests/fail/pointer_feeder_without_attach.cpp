#include <crui/crui.hpp>
#include <crui/pointer.hpp>
// A platform object that only detaches is no feeder: the pointer takes it as the function of a polled one.
struct half {
  void detach(crui::pointer_feed) {}
};
void run(crui::display& d, half& h) { crui::pointer mouse{d, h}; }
