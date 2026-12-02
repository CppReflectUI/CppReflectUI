#include <crui/crui.hpp>
#include <crui/one_of.hpp>
constexpr auto home = crui::column[crui::label({.text = "Home"})];
constexpr auto settings = crui::column[crui::label({.text = "Settings"})];
constinit crui::one_of<home, settings> slot;
void show() { slot.visit([](crui::held<home>) {}, [](crui::held<home>) {}, [](auto) {}); }
