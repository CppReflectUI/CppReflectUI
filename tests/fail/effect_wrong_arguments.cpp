#include <crui/crui.hpp>
constinit crui::state clicks{crui::counter{}};
constinit crui::effect log{[](const char*) {}, clicks};
