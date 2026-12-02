#include <crui/crui.hpp>
enum class sheet { a4, letter };
constinit crui::state<sheet> paper{sheet::a4};
constexpr auto ui = crui::group({})[crui::dropdown({.options = {"A4", "Letter"}, .selected = crui::bind(paper)})];
void f() { auto r = crui::mount<ui>(crui::screen_active()); }
