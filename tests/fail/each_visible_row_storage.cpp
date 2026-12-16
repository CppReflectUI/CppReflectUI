#include <crui/list.hpp>
#include <crui/crui.hpp>
struct stamp {
  template <const auto& Tree, std::size_t... Path>
  struct storage {
    int mark = 0;
  };
  template <const auto& Tree, std::size_t... Path>
  static lv_obj_t* build(lv_obj_t* parent, crui::detail::build_state&) {
    return parent;
  }
};
template <>
inline constexpr bool crui::detail::is_structural<stamp> = true;
using namespace crui::units;
struct row {
  const char* title;
};
constinit crui::list<row, 4> rows;
constinit crui::state pan{0 * px};
constexpr auto ui = crui::group(
    crui::each_visible(rows, {.at = crui::bind(pan), .row_size = 40 * px, .rows = 3}, crui::row(stamp{})));
void show(crui::obj screen) { auto root = crui::mount<ui>(screen); }
