#include <crui/crui.hpp>
constinit crui::state clicks{crui::counter{}};
constinit crui::state<bool> on{false};
// Every dependency is the state itself; the second one here is a pointer to it.
constinit crui::effect log{[](crui::counter, bool) {}, clicks, &on};
