// Draws the fonts that tests/glyphs.cpp names.
#include <crui/font.hpp>
#include <crui/look.hpp>

#include "glyphs_design.hpp"

const lv_font_t from_c = *LV_FONT_DEFAULT;

template <>
const crui::drawn_font crui::font_object<"text.title"> = crui::draw<"text.title">(barlow);
template <>
const crui::drawn_font crui::font_object<"text.plain"> = crui::draw<"text.plain">(barlow);
template <>
const crui::drawn_font crui::font_object<"text.reading"> = crui::draw<"text.reading">(barlow);
