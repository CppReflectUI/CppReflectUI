// A page of another file in a widget that has a font of its own.
#include <crui/crui.hpp>
#include <crui/font.hpp>
#include <crui/shown.hpp>

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

using namespace crui::units;

extern const crui::page home_page;
enum class screen { home, about };
constinit crui::state current{screen::home};
constexpr auto ui = crui::group({.style = {.text_font = crui::raw(crui::font<barlow_ttf>(16 * px, "0123456789"))}},
                                crui::shown(current, crui::is<screen::home>(home_page), crui::otherwise()));

void build(crui::obj parent) { static_cast<void>(crui::mount<ui>(parent)); }
