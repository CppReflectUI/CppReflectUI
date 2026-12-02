#include <crui/crui.hpp>

using namespace crui::units;

// set() holds a style by reference, so a style written in place is made with crui::style({...}).
void f(crui::view<"obj"> box) { box.set({.style = {.radius = crui::raw(2 * px)}}); }
