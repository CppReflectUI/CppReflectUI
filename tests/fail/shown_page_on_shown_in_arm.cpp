#include <crui/crui.hpp>
#include <crui/shown.hpp>
using namespace crui::units;
enum class page { home, settings };
constinit crui::state<page> current{page::home};
constexpr auto a = crui::label();
constexpr auto b = crui::label();
extern const crui::page home_page;
void start(crui::held<a>) {}
constexpr auto ui = crui::group()[crui::shown(current)[crui::is<page::home>(home_page, {.on_shown = &start}), crui::is<page::settings>(b)]];
void f(crui::obj parent) { auto root = crui::mount<ui>(parent); }
