#include <crui/icons.hpp>
#include <crui/crui.hpp>

// A name longer than any icon's by more than a typo has no near names, and the message lists none.
constexpr auto sentence = crui::label({.text = crui::glyph<"the-gear-icon-at-the-top-right-corner">});
