#include <crui/crui.hpp>
#include <crui/shown.hpp>

// Two arms that name the same value, neither of them the first value named.
enum class page { home, settings, ink };
constinit crui::state<page> current{page::home};
constexpr auto a = crui::label();
constexpr auto b = crui::label();
constexpr auto c = crui::label();
constexpr auto ui = crui::group()[crui::shown(current)[crui::is<page::home>(a), crui::is<page::ink>(b), crui::is<page::settings, page::ink>(c)]];
