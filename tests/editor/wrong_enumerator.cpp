// A wrong name in quotes is marked where it is written. Read by Clang with the editor
// stubs only (the test editor_wrong_enumerator); GCC reports it with CppReflectUI's own text.
// Clang gives two errors for each: one at the name, one at the variable it spoils.
#include <crui/crui.hpp>

// expected-error@+2 {{call to consteval function 'crui::stub::enum_arg<crui::stub::lv_align_names>}}
// expected-error@+1 {{constexpr variable 'one' must be initialized by a constant expression}}
constexpr auto one = crui::label({.align = "centre", .text = "Speed"});

// expected-error@+2 {{constexpr variable 'three' must be initialized by a constant expression}}
// expected-error@+2 {{call to consteval function 'crui::stub::enum_arg<crui::stub::lv_flex_align_names}}
constexpr auto three =
    crui::column({.flex_align = {"center", "middle", "start"}});

// expected-error@+2 {{call to consteval function 'crui::stub::enum_arg<crui::stub::lv_grad_dir_names>}}
// expected-error@+1 {{constexpr variable 'in_a_style' must be initialized by a constant expression}}
constexpr auto in_a_style = crui::style({.bg_grad_dir = "vertical"});

// Not a constant: the name is still checked.
void at_run_time(crui::view<"label"> label) {
  label.set({.align = "middel"});  // expected-error {{call to consteval function}}
  label.set({.align = "center"});
}

constexpr auto right = crui::label({.align = "center", .text = "Speed"});
