// `enabled` turns another style on and off. A constant style has no place for it.
#include <crui/crui.hpp>

constexpr auto s = crui::on("knob", {.enabled = {nullptr, true}});

int main() {}
