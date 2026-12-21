#include <crui/gesture.hpp>
#include <crui/crui.hpp>

using namespace crui::units;

// Two fingers size a state of crui::scale, not a length.
crui::state<crui::length> wide{100 * px};
crui::task<> wait(crui::obj sheet) {
  co_await crui::dragged(sheet, {.scale = crui::with_pinch(wide, 50 * px, 200 * px)});
}
