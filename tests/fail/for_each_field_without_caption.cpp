#include <crui/crui.hpp>
#include <crui/repeat.hpp>
#include <array>
enum class subpage { none, print, scan };
enum class other { x };
struct level { int percent; };
struct plain { int a; };
constexpr auto t = []<crui::field F> { return crui::label({.text = F.caption}); };
constexpr auto ui = crui::row[crui::for_each_field<plain>(t)];
void f(crui::obj s) { crui::mount<ui>(s); }
