// `enabled` turns another style of a widget on and off. It is not a value that a
// style holds, so a theme has no place for it.
#include <crui/crui.hpp>
#include <crui/theme.hpp>

constexpr auto mine = crui::theme({.button = {.style = {.enabled = {nullptr, true}}}});

int main() {}
