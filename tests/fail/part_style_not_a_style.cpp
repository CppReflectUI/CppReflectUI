#include <crui/crui.hpp>
constexpr auto styled_box(crui::style_value auto style) { return crui::box({.style = style}); }
constexpr auto ui = styled_box(5);  // crui::style({...})
