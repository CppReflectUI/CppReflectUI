#include <crui/crui.hpp>
#include <crui/screen_rest.hpp>

// The screen follows the setting, so the state must live as long.
crui::screen_rest rest{{.when = crui::state<crui::rest_when>{crui::rest_when::away}}};
