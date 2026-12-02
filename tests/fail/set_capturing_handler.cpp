#include <crui/crui.hpp>
// A handler in view.set is a function pointer, as in a tree: a lambda with a capture is refused.
void f(crui::view<"button"> b, int n) { b.set({.on_clicked = [n] { (void)n; }}); }
