// The ground of a part cannot be stated: only a state of the widget can have a ground of its own.
#include <crui/crui.hpp>

constexpr auto look = crui::on("knob", crui::text_ground(crui::raw(crui::rgb(0x202020))));
