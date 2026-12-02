#include <crui/crui.hpp>
#include <crui/repeat.hpp>
#include <array>
enum class subpage { none, print, scan };
enum class other { x };
struct level { int percent; };
constexpr auto t = []<subpage P> { return crui::label({.id = "tile", .text = "x"}); };
constexpr auto ui = crui::row[crui::for_each<subpage>(t)];
void f(crui::obj s) { crui::mount<ui>(s); }
