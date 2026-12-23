// A text whose opacity follows a state.
#include <crui/crui.hpp>

using namespace crui::units;

constinit crui::state<crui::percent> seen{crui::percent{50}};

constexpr auto ui = crui::group({.style = {.opa = crui::bind(seen)}}, crui::label({.text = "Save"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
