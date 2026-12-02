// A theme holds styles, so its values are design tokens too.
#include <crui/crui.hpp>
#include <crui/theme.hpp>

using namespace crui::units;

constexpr auto mine = crui::theme({.button = {.style = {.radius = 8 * px}}});

int main() {}
