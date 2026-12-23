#include <crui/crui.hpp>
#include <crui/navigator.hpp>

// A page of another file names what happens when its screen leaves in its own file.
enum class screen { map, home };
constinit crui::navigator nav{screen::home};
constexpr auto map_ui = crui::label();
constexpr auto home_ui = crui::label();
extern const crui::page map_page;
void left() {}
constexpr auto ui = crui::group(crui::shown(nav, {.back = crui::swipe_from("bottom", 24 * crui::px)}, crui::is<screen::map>(map_page, {.on_left = &left}), crui::is<screen::home>(home_ui)));
auto window(crui::obj on) { return crui::mount<ui>(on); }
