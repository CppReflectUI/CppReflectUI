#include <crui/crui.hpp>
constinit crui::state clicks{crui::counter{}};
constinit crui::computed doubled{[](crui::counter c) { return c.value * 2; }, clicks};
