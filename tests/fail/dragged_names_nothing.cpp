#include <crui/gesture.hpp>
#include <crui/crui.hpp>

// A drag names the states that follow the finger.
crui::task<> wait(crui::obj grid) {
  co_await crui::dragged(grid);
}
