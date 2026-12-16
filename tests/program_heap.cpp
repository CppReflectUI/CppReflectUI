// A program gives LVGL its heap (CPPREFLECTUI_PROGRAM_HEAP): what LVGL allocates lies inside it,
// and it serves a second application as it served the first. Only such a build can run this.

#include <crui/crui.hpp>

#include "check.hpp"

#include <cstddef>
#include <cstdint>

namespace {

using namespace crui::units;

//! [heap]
// A board places it: [[gnu::section(".ext_ram.bss")]] on an ESP32-S3, a section of its linker script on an STM32.
constinit crui::lvgl_heap heap;
//! [heap]
constinit crui::frame<200, 100> frame;

constexpr auto tree = crui::group(crui::label({.id = "name", .text = "in the program's heap"}));

bool inside_the_heap(const void* p) {
  const auto at = reinterpret_cast<std::uintptr_t>(p);
  const auto from = reinterpret_cast<std::uintptr_t>(heap.bytes);
  return at >= from && at < from + sizeof heap.bytes;
}

void lvgl_allocates_inside_the_heap() {
  //! [start]
  crui::application app{{.heap = heap}};
  //! [start]
  crui::display display{app, frame};
  auto root = crui::mount<tree>(display.screen());
  if (!root) return check(false);
  check(inside_the_heap(root->get<"name">().raw()));
  void* block = lv_malloc(64);
  check(block != nullptr && inside_the_heap(block));
  lv_free(block);
  check(app.heap().total > sizeof heap.bytes / 2 && app.heap().total <= sizeof heap.bytes);
}

}  // namespace

int main(int argc, char**) {
  if (argc > 1) {
    crui::application app;  // no heap: the precondition stops the program
    return 0;
  }
  lvgl_allocates_inside_the_heap();
  lvgl_allocates_inside_the_heap();
  return failures == 0 ? 0 : 1;
}
