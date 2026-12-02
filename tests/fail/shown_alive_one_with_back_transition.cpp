#include <crui/crui.hpp>
#include <crui/shown.hpp>
using namespace crui::units;
enum class page { home, settings };
constinit crui::state<page> current{page::home};
constexpr auto a = crui::label();
constexpr auto b = crui::label();
constexpr auto slide = crui::transition({.x = {100 * px, 0 * px}}, 200 * ms);
constexpr auto ui = crui::group()[crui::shown(current, {.alive = 1, .enter_back = slide})[crui::is<page::home>(a), crui::is<page::settings>(b)]];
void f(crui::obj parent) { auto root = crui::mount<ui>(parent); }
