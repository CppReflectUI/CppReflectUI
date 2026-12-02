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
struct row_id {
  int value;
};
struct row {
  row_id id;
};
constinit crui::list<row, 4> rows;
constexpr auto ui = crui::column(crui::each(rows, &row::id, crui::row(stamp{})));
void show(crui::obj screen) { auto root = crui::mount<ui>(screen); }
