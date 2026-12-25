// A theme styles every widget of a kind, wherever it stands.
#include <crui/crui.hpp>
#include <crui/theme.hpp>

constexpr auto look = crui::theme({.button = {.style = crui::touch_unchecked<"a test">}});
