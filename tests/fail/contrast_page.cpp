// A page of another file on a ground that its own file does not know.
#include <crui/crui.hpp>
#include <crui/shown.hpp>

using namespace crui::units;

enum class page { home, about };
constinit crui::state<page> current{page::home};
extern const crui::page home_page;

constexpr auto ui = crui::group({.style = {.bg_color = crui::raw(crui::rgb(0x000000)), .bg_opa = crui::raw(100 * crui::pct)}},
  crui::shown(current, crui::is<page::home>(home_page), crui::otherwise()));

void build(crui::obj screen) { (void)crui::mount<ui>(screen); }
