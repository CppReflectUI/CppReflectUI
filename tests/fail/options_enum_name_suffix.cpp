#include <lv/lv.hpp>
// The enum of the state is named as the options', with one more letter. The names differ, so the state does not follow the choice.
enum class sheets { a4, letter };
enum class sheet { a4, letter };
constinit lv::state<sheet> paper{sheet::a4};
constexpr auto ui = lv::group({})[lv::dropdown({.options = lv::options_of<sheets>, .selected = lv::bind(paper)})];
void f() { auto r = lv::mount<ui>(lv::screen_active()); }
