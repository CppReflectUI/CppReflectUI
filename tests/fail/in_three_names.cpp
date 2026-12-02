// crui::in: names of the selector that are no names.
#include <crui/animate.hpp>
#include <crui/crui.hpp>

using namespace crui::units;

crui::task<> f(crui::view<"arc"> arc) { co_await crui::animate(crui::in<"knob", "pressed", "checked">(arc), {.opa = {0 * pct, 100 * pct}}, 100 * ms); }

int main() {}
