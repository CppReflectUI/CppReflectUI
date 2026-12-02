#include <crui/crui.hpp>
constinit crui::state clicks{crui::counter{}};
constinit crui::state<bool> on{false};
// The function takes the values in the order of the dependencies: counter, then bool.
constinit crui::computed both{[](bool b, const char* c) { return b && c != nullptr; }, clicks, on};
