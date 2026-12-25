// A widget with a font of its own in more states than the check keeps.
#include <crui/crui.hpp>

consteval std::size_t fonts_of_thirteen_states() {
  crui::detail::glyphs::fonts all;
  for (lv_style_selector_t state = 1; state <= 13; ++state) all.add(state, nullptr);
  return all.states;
}
constexpr auto states = fonts_of_thirteen_states();
