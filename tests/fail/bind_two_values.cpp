#include <crui/crui.hpp>
struct offset { int value; };
constinit crui::state<offset> w{offset{10}};
constexpr auto ui = crui::box({.pos = crui::bind(w)});
void f(crui::obj s) { crui::mount<ui>(s); }
