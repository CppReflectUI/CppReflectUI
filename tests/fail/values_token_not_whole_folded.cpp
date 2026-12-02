#include <crui/crui.hpp>
static_assert(crui::styled<crui::angle>{crui::token<double>{2.5, crui::detail::from_design_tokens{}}}.raw() == 2);
