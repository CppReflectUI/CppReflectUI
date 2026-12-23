#include <crui/crui.hpp>
#include <crui/navigator.hpp>

// The options name no gesture that goes back.
enum class screen { map, home };
constinit crui::navigator nav{screen::home};
constexpr auto map_ui = crui::label();
constexpr auto home_ui = crui::label();
constexpr auto ui = crui::group(crui::shown(nav, {.alive = 2}, crui::is<screen::map>(map_ui), crui::is<screen::home>(home_ui)));
auto window(crui::obj on) { return crui::mount<ui>(on); }
