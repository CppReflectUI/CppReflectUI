#include <crui/crui.hpp>
constinit crui::state<bool> on{false};
constinit crui::state<bool> armed{false};
// Every dependency is the state itself; the second one here is a value.
bool both() {
  crui::computed all{[](bool a, bool b) { return a && b; }, on, armed.get()};
  return all.get();
}
