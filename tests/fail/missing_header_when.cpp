#include <crui/crui.hpp>
constinit crui::state<bool> online{false};
auto node = crui::when(online);
