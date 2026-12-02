// crui/crui.hpp alone: the error names the header of the name (crui/detail/missing.hpp).
#include <crui/crui.hpp>

crui::task<> wait(crui::obj ring) {
  co_await crui::hold(ring, crui::duration{1000});
}
