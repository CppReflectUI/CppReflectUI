#include <crui/crui.hpp>
#include <crui/keep.hpp>

// The values of a bool are known.
constinit crui::state_between<bool, 0, 1> muted{false};
