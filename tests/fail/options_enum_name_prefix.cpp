#include <lv/lv.hpp>
// The enum of the options is named as the state's, with one more letter. The names differ, so the state does not follow the choice.
enum class sheet { a4, letter };
enum class sheets { a4, letter };
constinit lv::state<sheets> paper{sheets::a4};
constexpr auto ui = lv::group({})[lv::dropdown({.options = lv::options_of<sheet>, .selected = lv::bind(paper)})];
void f() { auto r = lv::mount<ui>(lv::screen_active()); }
