#include <crui/crui.hpp>

constinit crui::lvgl_heap heap;

int main() {
  // This build of LVGL keeps a heap of its own.
  crui::application app{{.heap = heap}};
}
