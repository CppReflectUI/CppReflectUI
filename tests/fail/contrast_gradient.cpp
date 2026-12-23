// A text on a gradient of several colours.
#include <crui/crui.hpp>

using namespace crui::units;

constexpr lv_grad_dsc_t dusk{};  // C API

constexpr auto ui = crui::group({.style = {.bg_grad = &dusk, .bg_opa = crui::raw(100 * crui::pct)}}, crui::label({.text = "Berlin"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
