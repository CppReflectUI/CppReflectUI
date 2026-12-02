#include <crui/crui.hpp>
constexpr auto tap_button(crui::event_handler auto clicked) { return crui::button({.on_clicked = clicked}); }
constexpr auto ui = tap_button(42);  // a number is no handler
