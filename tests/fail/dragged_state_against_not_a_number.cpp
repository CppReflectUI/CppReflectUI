#include <crui/gesture.hpp>
#include <crui/crui.hpp>

// A finger moves a state of one whole number, not a bool, in either direction.
crui::state<bool> open{false};
crui::task<> wait(crui::obj grid) {
  co_await crui::dragged(grid, {.x = crui::against_finger(open, false, true)});
}
