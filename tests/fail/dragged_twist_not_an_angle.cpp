#include <crui/gesture.hpp>
#include <crui/crui.hpp>

// Two fingers turn a state of crui::angle or of crui::decidegrees, not a count.
crui::state<crui::counter> turns{crui::counter{0}};
crui::task<> wait(crui::obj sheet) {
  co_await crui::dragged(sheet, {.turn = crui::with_twist(turns)});
}
