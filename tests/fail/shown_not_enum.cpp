#include <crui/crui.hpp>
#include <crui/shown.hpp>
constinit crui::state<int> level{0};
constexpr auto a = crui::label();
constexpr auto ui = crui::group()[crui::shown(level)[crui::is<0>(a), crui::otherwise()]];
