// An icon with no font of its own.
#include <crui/crui.hpp>
#include <crui/icons.hpp>

constexpr auto ui = crui::icon<"gear">();

void build(crui::obj screen) { crui::place<ui>(screen); }
