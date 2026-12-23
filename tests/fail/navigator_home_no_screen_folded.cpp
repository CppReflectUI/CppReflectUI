#include <crui/crui.hpp>
#include <crui/navigator.hpp>

// The home screen is an enumerator, also where the call is part of a larger expression.
enum class screen { map, home };
struct program {
  crui::navigator<screen> nav;
};
constinit program p{crui::navigator{static_cast<screen>(2)}};
