// An animation moves a state of one whole number; a switch changes at once.
#include <crui/crui.hpp>

constinit crui::state lit{false};

crui::task<> fade() { co_await crui::animate(lit, true, 200 * crui::ms); }

int main() {}
