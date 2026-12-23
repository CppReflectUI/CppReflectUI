#include <crui/crui.hpp>
#include <crui/navigator.hpp>

// A property follows a navigator through a crui::computed.
enum class screen { map, home };
constinit crui::navigator nav{screen::home};
constexpr auto map_ui = crui::label();
constexpr auto home_ui = crui::label();
constexpr auto ui = crui::dropdown({.selected = crui::bind(nav)});
