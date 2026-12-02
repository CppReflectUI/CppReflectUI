#include <crui/crui.hpp>
#include <crui/one_of.hpp>
constexpr auto home = crui::column[crui::label({.text = "Home"})];
constexpr auto settings = crui::column[crui::label({.text = "Settings"})];
constexpr auto other = crui::column[crui::label({.text = "Other"})];
constinit crui::one_of<home, settings> slot;
void show() { slot.visit([](crui::held<home>) { return 1; }, [](auto) { return "two"; }); }
