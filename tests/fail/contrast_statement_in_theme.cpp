// A theme styles every widget of a kind, wherever it stands.
#include <crui/crui.hpp>
#include <crui/theme.hpp>

constexpr auto look = crui::theme({.label = {.style = crui::text_ground(crui::raw(crui::rgb(0x202020)))}});
