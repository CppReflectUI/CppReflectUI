#include <crui/crui.hpp>
#include <crui/shown.hpp>
enum class page { home, settings, ink };
constinit crui::state<page> current{page::home};
constexpr auto a = crui::label();
constexpr auto ui = crui::group()[crui::shown(current)[crui::otherwise(), crui::is<page::home>(a)]];
