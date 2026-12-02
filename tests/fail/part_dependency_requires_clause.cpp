#include <crui/crui.hpp>
int plain = 0;
template <auto& Count>
  requires crui::dependency<std::remove_cvref_t<decltype(Count)>>
constexpr auto shown() { return crui::label({.text = crui::bind(Count, "{}")}); }
constexpr auto ui = shown<plain>();  // an int is not a state
