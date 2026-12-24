// CppReflectUI compiles with -flto (set for this file in tests/CMakeLists.txt). GCC 16 cannot write a structured
// binding pack into an LTO stream (GCC bug 123970), so the run-time code of the library uses none: a tree with a
// style, a handler and a run-time set covers the three places that had one (apply_member, set_style_value).
#include <crui/crui.hpp>

namespace {

using namespace crui::units;

int clicks = 0;
void clicked() { ++clicks; }

constexpr auto ui = crui::column({.size = {100 * px, 60 * px}},
                               crui::arc({.id = "dial", .value = 10, .style = {.arc_width = crui::raw(4 * px)}}),
                               crui::button({.id = "go", .ext_click_area = 24, .on_clicked = &clicked}));

}  // namespace

int build(crui::obj parent, int value) {
  auto root = crui::mount<ui>(parent);
  if (!root) return 1;
  root->get<"dial">().set({.value = value});
  return clicks;
}
