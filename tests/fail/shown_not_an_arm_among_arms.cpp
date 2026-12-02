#include <crui/crui.hpp>
#include <crui/shown.hpp>

// One arm of crui::is and a tree that is no arm.
enum class page { home, settings };
constinit crui::state<page> current{page::home};
constexpr auto a = crui::label();
constexpr auto b = crui::label();
constexpr auto ui = crui::group()[crui::shown(current)[crui::is<page::home>(a), b]];
