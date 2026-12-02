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
constexpr auto ui = crui::column[stamp{}];
crui::obj give_away(crui::obj screen) {
  auto root = crui::mount<ui>(screen);
  return root.detach();
}
