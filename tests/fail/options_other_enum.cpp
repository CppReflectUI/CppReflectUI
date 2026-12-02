#include <crui/crui.hpp>
enum class quality { best, medium };
enum class sheet { a4, letter };
constinit crui::state<sheet> paper{sheet::a4};
constexpr auto ui = crui::group({})[crui::dropdown({.options = crui::options_of<quality>, .selected = crui::bind(paper)})];
void f() { auto r = crui::mount<ui>(crui::screen_active()); }
