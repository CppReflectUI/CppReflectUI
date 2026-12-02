#include <crui/list.hpp>
#include <crui/crui.hpp>
constexpr auto card = crui::row[crui::label({.id = "title"})];
void f(crui::obj row) { crui::row_view<card>{row}.get<"titel">(); }
