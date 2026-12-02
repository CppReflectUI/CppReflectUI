#include <crui/crui.hpp>
struct stamp {
  int storage = 0;  // not a template
  template <const auto& Tree, std::size_t... Path>
  static lv_obj_t* build(lv_obj_t* parent, crui::detail::build_state&) {
    return parent;
  }
};
template <>
inline constexpr bool crui::detail::is_structural<stamp> = true;
constexpr auto ui = crui::column[stamp{}];
void show(crui::obj screen) { auto root = crui::mount<ui>(screen); }
