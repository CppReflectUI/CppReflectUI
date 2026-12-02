#include <crui/gesture.hpp>
#include <crui/crui.hpp>

// The progress of a hold is a state of percents, not of another type.
crui::task<> wait(crui::obj ring, crui::state<int>& progress) {
  co_await crui::hold(ring, crui::duration{1000}, progress);
}
