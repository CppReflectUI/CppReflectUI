#include <crui/crui.hpp>
constexpr auto framed(crui::tree_node auto child) { return crui::group({})[child]; }
constexpr auto ui = framed("text");  // a node of a tree, such as crui::label({...})
