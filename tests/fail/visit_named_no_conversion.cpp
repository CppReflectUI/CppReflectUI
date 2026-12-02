#include <crui/crui.hpp>
#include <crui/one_of.hpp>
constexpr auto home = crui::column[crui::label({.text = "Home"})];
constexpr auto settings = crui::column[crui::label({.text = "Settings"})];
constinit crui::one_of<home, settings> slot;
#include <string_view>
void show() { slot.visit<int>([](crui::held<home>) { return 1; }, [](auto) { return std::string_view{"two"}; }); }
