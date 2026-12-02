#include <crui/crui.hpp>
int plain = 0;
template <crui::dependency auto& Count>
constexpr auto shown() { return crui::label({.text = crui::bind(Count, "{}")}); }
constexpr auto ui = shown<plain>();  // an int is not a state
