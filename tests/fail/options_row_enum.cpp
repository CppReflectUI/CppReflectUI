#include <crui/list.hpp>
#include <crui/crui.hpp>
enum class sheet { a4, letter };
struct job {
  sheet paper;
};
// A field of a row that holds an enum is no choice of options.
constexpr auto ui = crui::dropdown({.options = crui::options_of<sheet>, .selected = crui::bind(&job::paper)});
