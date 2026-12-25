// A theme speaks of every widget of a kind.
#include <crui/crui.hpp>
#include <crui/theme.hpp>

constexpr auto look = crui::theme({.label = {.style = crui::glyphs_unchecked<"a test">}});
