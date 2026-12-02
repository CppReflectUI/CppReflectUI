#include <crui/list.hpp>
#include <crui/crui.hpp>
constexpr int not_a_tree = 1;
void f(crui::obj row) { crui::row_view<not_a_tree>{row}; }
