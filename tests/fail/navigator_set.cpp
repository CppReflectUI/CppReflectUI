#include <crui/crui.hpp>
#include <crui/navigator.hpp>

// The program does not set the screen.
enum class screen { map, home };
constinit crui::navigator nav{screen::home};
constexpr auto map_ui = crui::label();
constexpr auto home_ui = crui::label();
void open_the_map() { nav.set(screen::map); }
