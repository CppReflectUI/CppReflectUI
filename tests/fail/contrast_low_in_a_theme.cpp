// A text that one of the declared themes makes too faint.
#include <crui/crui.hpp>
#include <crui/signal.hpp>

using namespace crui::units;

template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark, crui::signal::day>;

constexpr auto ui = crui::label({.text = "Save", .style = {.text_color = crui::raw(crui::rgb(0xdddddd))}});

void build(crui::obj screen) { crui::place<ui>(screen); }
