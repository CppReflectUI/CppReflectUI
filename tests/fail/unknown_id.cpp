#include <crui/crui.hpp>
constexpr auto ui = crui::box[crui::label({.id = "title"})];
void f(crui::obj screen) { crui::mount<ui>(screen)->get<"titel">(); }
