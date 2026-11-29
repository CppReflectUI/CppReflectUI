#include <lv/lv.hpp>
// Two enum names of one length whose last letters differ, the options' before the state's in the alphabet.
enum class size_a { small, large };
enum class size_b { small, large };
constinit lv::state<size_b> chosen{size_b::small};
constexpr auto ui = lv::group({})[lv::dropdown({.options = lv::options_of<size_a>, .selected = lv::bind(chosen)})];
void f() { auto r = lv::mount<ui>(lv::screen_active()); }
