#include <crui/icons.hpp>
#include <crui/crui.hpp>

// A name that is no icon of Phosphor stops the build and lists the nearest names.
constexpr auto back = crui::label({.text = crui::glyph<"arow-left">});
