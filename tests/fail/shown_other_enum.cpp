#include <crui/crui.hpp>
#include <crui/shown.hpp>
enum class page { home, settings };
enum class look { light, dark };
constinit crui::state<page> current{page::home};
constexpr auto a = crui::label();
constexpr auto ui = crui::group()[crui::shown(current)[crui::is<look::light>(a), crui::otherwise()]];
