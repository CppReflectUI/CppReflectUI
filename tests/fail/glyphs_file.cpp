// A font that a file of C defines.
#include <crui/crui.hpp>

extern const lv_font_t from_c;
constexpr auto ui = crui::label({.text = "Save", .style = {.text_font = crui::raw(&from_c)}});

void build(crui::obj screen) { crui::place<ui>(screen); }
