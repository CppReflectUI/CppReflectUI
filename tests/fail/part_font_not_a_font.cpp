#include <crui/font.hpp>
#include <crui/crui.hpp>
constexpr auto titled(const char* text, const crui::font_value auto& font) { return crui::label({.text = text, .style = {.text_font = font}}); }
constexpr auto ui = titled("Title", 14);  // a font comes from crui::typeface, crui::raw(...) or crui::bind(...)
