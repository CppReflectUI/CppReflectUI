#include <crui/crui.hpp>
#include <crui/shown.hpp>
enum class page { home, settings };
constinit crui::state<page> current{page::home};
constexpr auto ui = crui::group()[crui::shown(current)[crui::is<page::home>(crui::label()), crui::otherwise()]];
void f(crui::obj parent) { auto root = crui::mount<ui>(parent); }
