// crui/crui.hpp alone: the error names the header of the name (crui/detail/missing.hpp).
#include <crui/crui.hpp>

enum class screen { map, home };
constinit crui::navigator nav{screen::home};
