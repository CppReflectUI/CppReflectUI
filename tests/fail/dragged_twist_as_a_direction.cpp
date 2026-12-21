#include <crui/gesture.hpp>
#include <crui/crui.hpp>

using namespace crui::units;

// A heading follows two fingers: it is the drag's .turn, not one of its directions.
crui::state<crui::angle> heading{0 * deg};
crui::task<> wait(crui::obj sheet) {
  co_await crui::dragged(sheet, {.y = crui::with_twist(heading)});
}
