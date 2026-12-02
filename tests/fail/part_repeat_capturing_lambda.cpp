#include <crui/crui.hpp>
#include <crui/repeat.hpp>
// The part of crui::for_each runs in the compiler: a capture is refused at the call.
enum class subpage { none, print };
constexpr auto ui = crui::row[crui::for_each<subpage>([k = 1]<subpage P> { return crui::label({.text = "x"}); })];
void f(crui::obj s) { crui::mount<ui>(s); }
