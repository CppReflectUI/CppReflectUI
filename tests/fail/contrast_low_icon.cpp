// An icon needs less contrast than a text, and this one has less than that.
#include <crui/crui.hpp>
#include <crui/icons.hpp>

using namespace crui::units;

constexpr auto ui = crui::icon<"plus">({.style = {.text_color = crui::raw(crui::rgb(0xbbbbbb))}});

void build(crui::obj screen) { crui::place<ui>(screen); }
