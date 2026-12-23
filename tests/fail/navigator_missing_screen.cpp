#include <crui/crui.hpp>
#include <crui/navigator.hpp>

// Every screen has an arm, or going to it would show nothing.
enum class screen { map, home };
constinit crui::navigator nav{screen::home};
constexpr auto map_ui = crui::label();
constexpr auto home_ui = crui::label();
constexpr auto ui = crui::group(crui::shown(nav, {.back = crui::swipe_from("bottom", 24 * crui::px)}, crui::is<screen::map>(map_ui)));
