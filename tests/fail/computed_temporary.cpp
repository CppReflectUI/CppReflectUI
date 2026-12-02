#include <crui/crui.hpp>
bool negated() {
  crui::computed off{[](bool b) { return !b; }, crui::state<bool>{false}};
  return off.get();
}
