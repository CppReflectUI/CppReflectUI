#include <crui/crui.hpp>
#include <crui/navigator.hpp>

// The home screen is an enumerator.
enum class screen { map, home };
constinit crui::navigator nav{static_cast<screen>(2)};
