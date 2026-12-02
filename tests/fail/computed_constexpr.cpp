#include <crui/crui.hpp>
constinit crui::state<bool> on{false};
// A computed is `constinit`, like a state.
constexpr crui::computed off{[](bool b) { return !b; }, on};
