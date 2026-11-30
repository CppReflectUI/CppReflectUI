// CppReflectUI compiles with -flto (set for this file in tests/CMakeLists.txt). GCC 16 cannot write a structured
// binding pack into an LTO stream (GCC bug 123970), so the run-time code of the library uses none: a tree with a
// style, a handler and a run-time set covers the three places that had one (apply_member, set_style_value).
#include <lv/lv.hpp>

namespace {

using namespace lv::units;

int clicks = 0;
void clicked() { ++clicks; }

constexpr auto ui = lv::column({.size = {100 * px, 60 * px}},
                               lv::arc({.id = "dial", .value = 10, .style = {.arc_width = lv::raw(4 * px)}}),
                               lv::button({.id = "go", .on_clicked = &clicked}));

}  // namespace

int build(lv::obj parent, int value) {
  auto root = lv::mount<ui>(parent);
  if (!root) return 1;
  root->get<"dial">().set({.value = value});
  return clicks;
}
