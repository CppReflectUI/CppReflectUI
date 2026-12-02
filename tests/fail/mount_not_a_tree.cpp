#include <crui/crui.hpp>
constexpr int not_a_tree = 1;
void f(crui::obj s) { crui::mount<not_a_tree>(s); }
