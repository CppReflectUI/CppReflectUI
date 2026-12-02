#include <crui/crui.hpp>
#include <crui/repeat.hpp>
#include <array>
enum class subpage { none, print, scan };
enum class other { x };
struct level { int percent; };
constexpr std::array<level, 0> none{};
constexpr auto t = []<level L> { return crui::label({.text = "x"}); };
constexpr auto ui = crui::row[crui::for_each<none>(t)];
void f(crui::obj s) { crui::mount<ui>(s); }
