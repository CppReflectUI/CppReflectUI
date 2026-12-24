#include <crui/crui.hpp>
#include <crui/keep.hpp>

// The value a setting starts from is one it may have.
constinit crui::state_between<crui::counter, 0, 100> volume{crui::counter{101}};
