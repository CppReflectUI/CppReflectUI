#include <crui/crui.hpp>
#include <crui/scenario.hpp>
bool ticked(crui::obj box) { return crui::has_state<"ticked">(box); }
