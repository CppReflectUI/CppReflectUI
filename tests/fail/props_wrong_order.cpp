#include <crui/crui.hpp>
// The id comes first: a property before it is out of order, and GCC says so.
constexpr auto ui = crui::label({.text = "x", .id = "title"});  // order on purpose
