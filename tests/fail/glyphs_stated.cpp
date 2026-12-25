// The code says what the font holds, and the text has more.
#include <crui/crui.hpp>

extern const lv_font_t from_c;
constexpr auto ui = crui::label({.text = "21%", .style = crui::style({.text_font = crui::raw(&from_c)}) | crui::font_holds("0123456789")});

void build(crui::obj screen) { crui::place<ui>(screen); }
