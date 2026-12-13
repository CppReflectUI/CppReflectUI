// A length in a style follows a state of a length, not of a percentage: the watcher would
// read 50 percent as 50 pixels.
#include <crui/crui.hpp>

constinit crui::state half{crui::percent{50}};
constexpr auto ui = crui::group({.style = crui::style({.translate_x = crui::bind(half)})});

int main() {}
