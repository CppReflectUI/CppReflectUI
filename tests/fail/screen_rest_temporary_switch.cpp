#include <crui/crui.hpp>
#include <crui/screen_rest.hpp>

// The screen follows the switch, so the state must live as long.
crui::screen_rest rest{{.lit_while = crui::state<bool>{true}}};
