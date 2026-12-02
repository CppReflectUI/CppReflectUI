#include <crui/crui.hpp>
enum class page { home, settings };
constinit crui::state<page> current{page::home};
auto node = crui::shown(current);
