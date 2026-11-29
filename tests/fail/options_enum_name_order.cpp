#include <lv/lv.hpp>
// Two enum names of one length whose last letters differ, the state's before the options' in the alphabet.
enum class size_b { small, large };
enum class size_a { small, large };
constinit lv::state<size_a> chosen{size_a::small};
constexpr auto ui = lv::group({})[lv::dropdown({.options = lv::options_of<size_b>, .selected = lv::bind(chosen)})];
void f() { auto r = lv::mount<ui>(lv::screen_active()); }
