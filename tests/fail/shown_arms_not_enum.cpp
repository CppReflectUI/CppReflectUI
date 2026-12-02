#include <crui/crui.hpp>
#include <crui/shown.hpp>
constinit crui::state<crui::counter> count{crui::counter{}};
constexpr auto a = crui::label();
constexpr auto ui = crui::group(crui::shown(count, crui::otherwise(a)));
