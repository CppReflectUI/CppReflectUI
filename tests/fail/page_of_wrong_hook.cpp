#include <crui/crui.hpp>
#include <crui/shown.hpp>
using namespace crui::units;
enum class page { home, settings };
constinit crui::state<page> current{page::home};
constexpr auto a = crui::label();
constexpr auto b = crui::label();
void start(crui::held<b>) {}
constinit const crui::page home_page = crui::page_of<a, {.on_shown = &start}>;
