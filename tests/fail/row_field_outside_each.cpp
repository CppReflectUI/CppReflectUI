#include <crui/list.hpp>
#include <crui/crui.hpp>
struct track {
  const char* title;
};
constexpr auto ui = crui::column(crui::label({.text = crui::bind(&track::title)}));
void f(crui::obj screen) { crui::mount<ui>(screen); }
