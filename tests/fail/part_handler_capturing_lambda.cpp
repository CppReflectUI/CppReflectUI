#include <crui/crui.hpp>
// A part that builds a constexpr tree takes a crui::tree_handler: the capture is refused at its call.
int taps = 0;
constexpr auto tap_button(crui::tree_handler auto clicked) { return crui::button({.on_clicked = clicked}); }
constexpr auto make(int n) { return tap_button([n] { taps += n; }); }
constexpr auto ui = make(1);
