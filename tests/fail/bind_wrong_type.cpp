#include <crui/crui.hpp>
constinit crui::state<bool> on{false};
constexpr auto ui = crui::arc({.value = crui::bind(on)});
