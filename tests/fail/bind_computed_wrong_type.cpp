#include <crui/crui.hpp>
constinit crui::state clicks{crui::counter{}};
constinit crui::computed any{[](crui::counter c) { return c.value > 0; }, clicks};
constexpr auto ui = crui::arc({.value = crui::bind(any)});
