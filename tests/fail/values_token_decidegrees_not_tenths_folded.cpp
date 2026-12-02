#include <crui/crui.hpp>
static_assert(crui::styled<crui::decidegrees>{crui::token<double>{22.55, crui::detail::from_design_tokens{}}}.raw() == 225);
