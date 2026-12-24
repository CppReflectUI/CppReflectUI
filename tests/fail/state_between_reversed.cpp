#include <crui/crui.hpp>
#include <crui/keep.hpp>

// The range is written the wrong way round.
constinit crui::state_between<crui::counter, 100, 0> volume{crui::counter{40}};
