#include <crui/gesture.hpp>
#include <crui/crui.hpp>

// A finger moves a state of one whole number, not a bool.
crui::state<bool> open{false};
crui::task<> wait(crui::obj grid) {
  co_await crui::dragged(grid, {.x = crui::with_finger(open, false, true)});
}
