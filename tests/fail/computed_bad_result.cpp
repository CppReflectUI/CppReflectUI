#include <crui/crui.hpp>
constinit crui::state clicks{crui::counter{}};
constinit crui::computed half{[](crui::counter c) { return c.value / 2.0; }, clicks};
