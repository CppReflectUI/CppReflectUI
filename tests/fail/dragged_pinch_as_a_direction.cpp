#include <crui/gesture.hpp>
#include <crui/crui.hpp>

// A scale follows two fingers: it is the drag's .scale, not one of its directions.
crui::state<crui::scale> zoom{crui::scale{}};
crui::task<> wait(crui::obj sheet) {
  co_await crui::dragged(sheet, {.x = crui::with_pinch(zoom, crui::scale{64}, crui::scale{1024})});
}
