#include <crui/crui.hpp>
constexpr auto shown(const crui::dependency auto& count) { return crui::label({.text = crui::bind(count, "{}")}); }
constexpr auto ui = shown(5);  // a state, not a number
