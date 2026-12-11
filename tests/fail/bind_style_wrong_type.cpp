// A style value follows a state of what it holds: a scale is a whole number, not a bool.
#include <crui/crui.hpp>

constinit crui::state<bool> on{false};
constexpr auto ui = crui::group({.style = crui::style({.transform_scale = crui::bind(on)})});

int main() {}
