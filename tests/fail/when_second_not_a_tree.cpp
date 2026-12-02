#include <crui/crui.hpp>
#include <crui/shown.hpp>
constinit crui::state<bool> online{false};
constexpr auto ui = crui::group(crui::when(online, 5));
