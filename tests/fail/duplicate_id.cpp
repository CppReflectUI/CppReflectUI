#include <crui/crui.hpp>
constexpr auto ui = crui::box({.id = "a"})[crui::label({.id = "a"})];
void f(crui::obj screen) { crui::mount<ui>(screen); }
